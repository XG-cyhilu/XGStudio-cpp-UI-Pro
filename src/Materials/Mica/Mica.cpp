// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Mica 的输入：桌面壁纸。读一次、缩到 640 宽、糊一次，然后就是一张静态图。
//
// 和 d2d-mica 的差别：它在壁纸原始分辨率上跑 sigma 80（4K 壁纸一次几亿像素），
// 这里缩到烘焙宽度再糊，成本降两个数量级，而 Mica 本来就看不见细节。

#include "xgui/Materials/Mica/Mica.h"

#include "xgui/Renderer.h"

#include "d3d/RenderCore.h"

#include <wincodec.h>

#include <cmath>
#include <string>
#include <vector>

namespace xgui {

namespace {

std::wstring DesktopWallpaperPath() {
    wchar_t buf[MAX_PATH] = {};
    if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, buf, 0) && buf[0])
        return buf;
    return std::wstring();
}

// 烘焙失败会安静地退化成纯色，所以输入源的情况必须留痕
void MicaLog(const wchar_t* fmt, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    vswprintf_s(buf, fmt, ap);
    va_end(ap);
    FILE* f = _wfopen(L"xgui.log", L"a, ccs=UTF-8");
    if (f) { fwprintf(f, L"%s\n", buf); fclose(f); }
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

// 读壁纸 -> 缩到烘焙尺寸 -> 上传 -> GPU 模糊 -> 拉伸进材质纹理。
// 去饱和/亮度/染色都不在这里，留给像素着色器按实例参数现算。
bool Renderer::BakeMicaLike(const MaterialSpec& spec) {
    if (!core_ || !core_->Ready()) return false;

    const int bw = (int)Clampf(spec.bakeWidth, 64.f, 2048.f);
    const int bh = (bw * 9) / 16;

    // 先铺一层不透明底：读不到壁纸（纯色桌面、远程会话）时这就是最终画面
    std::vector<uint8_t> px((size_t)bw * bh * 4);
    {
        const uint32_t c = spec.fallback.Key();   // 0xAARRGGBB
        const uint8_t b = (uint8_t)(c & 0xFF), g = (uint8_t)((c >> 8) & 0xFF);
        const uint8_t r = (uint8_t)((c >> 16) & 0xFF), a = (uint8_t)((c >> 24) & 0xFF);
        for (size_t i = 0; i < (size_t)bw * bh; ++i) {
            px[i * 4 + 0] = b;
            px[i * 4 + 1] = g;
            px[i * 4 + 2] = r;
            px[i * 4 + 3] = a;
        }
    }

    bool haveSource = false;
    const std::wstring path = DesktopWallpaperPath();
    if (!path.empty() && wic_) {
        Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
        if (SUCCEEDED(wic_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                      WICDecodeMetadataCacheOnLoad, &dec)) && dec) {
            Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
            if (SUCCEEDED(dec->GetFrame(0, &frame)) && frame) {
                // 用 scaler 一步到位：独立缩放两轴，壁纸比例和窗口不一致时直接拉伸，
                // 糊过之后看不出来
                Microsoft::WRL::ComPtr<IWICBitmapScaler> scaler;
                if (SUCCEEDED(wic_->CreateBitmapScaler(&scaler)) && scaler &&
                    SUCCEEDED(scaler->Initialize(frame.Get(), (UINT)bw, (UINT)bh,
                                                 WICBitmapInterpolationModeFant))) {
                    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
                    if (SUCCEEDED(wic_->CreateFormatConverter(&conv)) && conv &&
                        SUCCEEDED(conv->Initialize(scaler.Get(), GUID_WICPixelFormat32bppPBGRA,
                                                   WICBitmapDitherTypeNone, nullptr, 0.f,
                                                   WICBitmapPaletteTypeMedianCut))) {
                        const UINT stride = (UINT)bw * 4;
                        if (SUCCEEDED(conv->CopyPixels(nullptr, stride, (UINT)px.size(),
                                                       px.data())))
                            haveSource = true;
                    }
                }
            }
        }
    }

    // 一张临时纹理当模糊源。烘一次就丢，没必要留在成员里。
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)bw;
    td.Height = (UINT)bh;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA init = {};
    init.pSysMem = px.data();
    init.SysMemPitch = (UINT)bw * 4;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> srcTex;
    if (FAILED(core_->Device()->CreateTexture2D(&td, &init, &srcTex)) || !srcTex) return false;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srcSRV;
    if (FAILED(core_->Device()->CreateShaderResourceView(srcTex.Get(), nullptr, &srcSRV)) ||
        !srcSRV)
        return false;

    // sigma 传的是烘焙尺度下的像素；BlurTexture 会先降到四分之一尺寸再糊
    const float sigma = haveSource ? (std::max)(0.f, spec.blurSigma) : 0.f;
    if (!core_->BakeMaterialPass(srcSRV.Get(), bw, bh, sigma, false)) return false;

    MicaLog(L"[mica] baked %dx%d sigma=%.1f source=%d", bw, bh, sigma, haveSource ? 1 : 0);
    return true;
}

} // namespace xgui
