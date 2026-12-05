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
    // 数值照 Fluent 2 的 Mica 主题资源：浅色 #F3F3F3 / 0.50，深色 #202020 / 0.80
    s.tint = dark ? Color::Hex(0xFF202020) : Color::Hex(0xFFF3F3F3);
    s.tintOpacity = dark ? 0.80f : 0.50f;
    s.luminosity = s.tint;
    s.luminosityOpacity = 1.0f;
    s.blurSigma = 9.f;          // 640 宽尺度上的值，不是 DIP
    s.noiseOpacity = 0.02f;
    s.fallback = dark ? Color::Hex(0xFF202020) : Color::Hex(0xFFF3F3F3);
    s.bakeWidth = 640.f;
    return s;
}

MaterialSpec MicaFallbackSpec(bool dark, const Color& desktopColor) {
    MaterialSpec s = MicaSpec(dark);
    s.tint = desktopColor;
    s.luminosity = desktopColor;
    s.blurSigma = 0.f;          // 没有壁纸就没有可糊的东西
    return s;
}

// 两种 Mica 共用这条烘焙路径：读壁纸 -> 缩到烘焙尺寸 -> blur -> 两次 blend。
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
    e.satFx->SetValue(D2D1_SATURATION_PROP_SATURATION, backdropActive_ ? 1.f : 0.f);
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
    dc_->DrawImage(e.colorBlend.Get(), D2D1::Point2F(0.f, 0.f), D2D1::RectF(0.f, 0.f, (float)w, (float)h),
                   D2D1_INTERPOLATION_MODE_LINEAR);
    if (e.spec.noiseOpacity > 0.f) {
        if (ID2D1BitmapBrush* nb = NoiseBrush()) {
            nb->SetOpacity(e.spec.noiseOpacity);
            nb->SetTransform(D2D1::Matrix3x2F::Identity());
            dc_->FillRectangle(D2D1::RectF(0.f, 0.f, (float)w, (float)h), nb);
        }
    }
    const HRESULT hr = dc_->EndDraw();
    dc_->SetTarget(nullptr);

    // 读不到壁纸（纯色桌面 / 远程会话）：保留 Clear 出来的纯色底，也算成功
    (void)haveSource;
    return SUCCEEDED(hr);
}

} // namespace xgui
