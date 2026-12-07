// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Mica 的输入：桌面壁纸。读一次、缩一次、糊一次，然后就是一张静态位图。
//
// 和 d2d-mica 的差别：它在壁纸原始分辨率上跑 sigma 80（4K 壁纸一次几亿像素），
// 这里先用 BitmapSource 的 SCALE 缩到 640 宽再糊，成本降两个数量级，
// 而 Mica 本来就看不见细节。

#include "xgui/Materials/Mica/Mica.h"

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>
#include <d2d1effects_2.h>
#include <wincodec.h>

#include <cmath>
#include <string>

namespace xgui {

namespace {

std::wstring DesktopWallpaperPath() {
    wchar_t buf[MAX_PATH] = {};
    if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, buf, 0) && buf[0])
        return buf;
    return std::wstring();
}

} // namespace

MaterialSpec MicaSpec(bool dark) {
    MaterialSpec s;
    s.kind = MaterialKind::Mica;
    // tint 照 Fluent 2 的 Mica 资源：浅色 #F3F3F3 / 深色 #202020。
    // 权重比官方资源（0.50 / 0.80）更高一点（0.72 / 0.68），因为 Win11 拿到的是 DWM
    // 匀化过的壁纸，我们糊的是原图，得多压一层才不留色块。真正让窗口不脏的是下面的
    // 去饱和 + 亮度归一：壁纸被推到和 tint 同一量级之后，权重才有意义。
    s.tint = dark ? Color::Hex(0xFF202020) : Color::Hex(0xFFF3F3F3);
    s.tintOpacity = dark ? 0.68f : 0.72f;
    // 去饱和是关键的另一半：Win11 的 Mica 几乎看不出壁纸的色相，只留明暗块。
    s.saturation = dark ? 0.40f : 0.30f;
    // 亮度归一：把糊过的壁纸压平再抬到主题色的量级（out = in * k + o）。
    // 暗壁纸不压不抬的话，15% 的空档就能把 #F3F3F3 拖成 #D2D7D8 那种脏灰绿；
    // 反过来只做乘法又会把亮部顶爆成一片白。这组数是按"壁纸暗部 R≈40、亮部 R≈120"
    // 推到浅色 235~250 / 深色 26~38 算的。
    s.lumScale = dark ? 0.15f : 0.20f;
    s.lumOffset = dark ? 0.078f : 0.89f;
    s.bakeWidth = 640.f;
    // sigma 必须按"占宽度的比例"换算，不能直接抄像素值。
    // 参考实现（d2d-mica）在 1920 宽的壁纸原图上跑 sigma 80，即宽度的 1/24；
    // 我们烘在 640 宽的缩略图上，等效值就是 640/24 ≈ 27。
    // 之前写 9（1/71）糊得太轻，壁纸的亮斑和轮廓全留在窗口底上，看着像张模糊壁纸。
    s.blurSigma = s.bakeWidth / 24.f;
    s.noiseOpacity = 0.02f;
    s.fallback = dark ? Color::Hex(0xFF202020) : Color::Hex(0xFFF3F3F3);
    return s;
}

MaterialSpec MicaFallbackSpec(bool dark, const Color& desktopColor) {
    MaterialSpec s = MicaSpec(dark);
    s.tint = desktopColor;
    s.blurSigma = 0.f;          // 没有壁纸就没有可糊的东西
    return s;
}

// 两种 Mica 共用这条烘焙路径：读壁纸 -> 缩到烘焙尺寸 -> blur -> 向 tint 色淡入。
bool Renderer::BakeMicaLike(MaterialEntry& e) {
    if (!dc_) return false;

    const int w = (int)Clampf(e.spec.bakeWidth, 64.f, 2048.f);
    const int h = (w * 9) / 16;

    const std::wstring path = DesktopWallpaperPath();
    bool haveSource = false;

    if (!path.empty() && wic_) {
        Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
        if (SUCCEEDED(wic_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                      WICDecodeMetadataCacheOnLoad, &dec)) && dec) {
            Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
            if (SUCCEEDED(dec->GetFrame(0, &frame)) && frame) {
                UINT sw = 0, sh = 0;
                frame->GetSize(&sw, &sh);
                if (sw > 0 && sh > 0) {
                    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
                    if (SUCCEEDED(wic_->CreateFormatConverter(&conv)) && conv &&
                        SUCCEEDED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                                   WICBitmapDitherTypeNone, nullptr, 0.f,
                                                   WICBitmapPaletteTypeMedianCut))) {
                        e.srcFx->SetValue(D2D1_BITMAPSOURCE_PROP_WIC_BITMAP_SOURCE, conv.Get());
                        // 独立缩放两轴：壁纸比例和窗口不一致时直接拉伸，糊过之后看不出来
                        e.srcFx->SetValue(D2D1_BITMAPSOURCE_PROP_SCALE,
                                          D2D1::Vector2F((float)w / (float)sw,
                                                         (float)h / (float)sh));
                        haveSource = true;
                    }
                }
            }
        }
    }

    // 输入接上：src -> 饱和度 -> 模糊
    // 失焦（backdropActive_ == false）直接全灰，等于 Win11 的"非活动窗口去饱和"
    e.satFx->SetValue(D2D1_SATURATION_PROP_SATURATION,
                      backdropActive_ ? e.spec.saturation : 0.f);
    e.blurFx->SetInputEffect(0, e.satFx.Get());

    // 目标位图（尺寸固定，窗口缩放不重烘）
    if (!e.baked) {
        D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.f, 96.f);
        if (FAILED(dc_->CreateBitmap(D2D1::SizeU((UINT)w, (UINT)h), nullptr, 0, &props, &e.baked)))
            return false;
    }

    dc_->SetTarget(e.baked.Get());
    dc_->BeginDraw();
    dc_->SetTransform(D2D1::Matrix3x2F::Identity());
    dc_->Clear(e.spec.fallback.WithAlpha(1.f).D2D());   // 不透明底，保证投影/边缘不露黑
    Microsoft::WRL::ComPtr<ID2D1Image> out;
    e.tintFade->GetOutput(&out);
    dc_->DrawImage(out.Get(), D2D1::Point2F(0.f, 0.f), D2D1::RectF(0.f, 0.f, (float)w, (float)h),
                   D2D1_INTERPOLATION_MODE_LINEAR);
    // 噪声不烘在这张 640 宽的图里：它会被拉伸到窗口尺寸，颗粒跟着变大变糊。
    // 由 DrawBackdrop 在最终分辨率上 1:1 铺一遍。
    const HRESULT hr = dc_->EndDraw();
    dc_->SetTarget(nullptr);

    // 读不到壁纸（纯色桌面 / 远程会话）：保留 Clear 出来的纯色底，也算成功
    (void)haveSource;
    return SUCCEEDED(hr);
}

} // namespace xgui
