// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Acrylic 的输入：本帧开始前已经画好的画面。
//
// 和 WinUI 的 BackdropBrush 相比少了一件事：我们自己要先把那块画面拷出来。
// 拷贝走 D3D 层的 CopySubresourceRegion（D2D 不允许同一张位图既当源又当目标），
// 而且只拷面板并集那一块，所以一帧的成本跟面板面积成正比，跟窗口大小无关。

#include "xgui/Materials/Acrylic/Acrylic.h"

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>
#include <d2d1effects_2.h>

#include <cmath>

namespace xgui {

MaterialSpec AcrylicSpec(bool dark) {
    MaterialSpec s;
    s.kind = MaterialKind::Acrylic;
    // Fluent 2 的 Acrylic 资源：TintColor #FCFCFC / TintOpacity 0.0 / TintLuminosityOpacity 0.85。
    // 官方那 0.85 是把背景"提亮到接近白"的亮度替换，这条链里用不了（见 Material.cpp 的注释），
    // 折成等价的轻微白色淡入——玻璃必须比周围亮一点点，否则一压在白卡片上就显得发脏。
    s.tint = dark ? Color::Hex(0xFF2C2C2C) : Color::Hex(0xFFFCFCFC);
    s.tintOpacity = dark ? 0.72f : 0.55f;
    s.blurSigma = 28.f;          // 1:1 烘焙，WinUI 的 BlurRadius 30 在这个尺度上刚好
    s.noiseOpacity = 0.02f;
    s.fallback = dark ? Color::Hex(0xFF2C2C2C) : Color::Hex(0xFFF9F9F9);
    return s;
}

MaterialSpec AcrylicPlainSpec(bool dark) {
    MaterialSpec s = AcrylicSpec(dark);
    s.blurSigma = 0.f;           // 只叠色，不糊
    return s;
}

bool Renderer::BakeAcrylic(MaterialEntry& e) {
    if (!dc_ || !snapBmp_) return false;
    const Rect& uni = MaterialUnion();
    if (uni.Empty()) return false;
    const int w = (int)std::ceil(uni.w);
    const int h = (int)std::ceil(uni.h);
    if (w <= 0 || h <= 0) return false;

    // 快照直接当模糊输入。不透明底不靠 Flood+Composite 去垫（那条路会让
    // 效果图的输出范围变成无限大，D2D 直接报 0x8899001E），改成烘焙时先
    // Clear(fallback)，模糊结果再叠上去。
    e.blurFx->SetInput(0, snapBmp_.Get());

    // 烘焙图与快照同尺寸、96dpi：绘制时 DIP 坐标就是 1:1，取子区不用换算
    if (!e.baked) {
        D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.f, 96.f);
        if (FAILED(dc_->CreateBitmap(D2D1::SizeU((UINT)w, (UINT)h), nullptr, 0, &props, &e.baked)))
            return false;
    } else {
        D2D1_SIZE_U sz = e.baked->GetPixelSize();
        if ((int)sz.width != w || (int)sz.height != h) {
            e.baked.Reset();
            D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_TARGET,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.f, 96.f);
            if (FAILED(dc_->CreateBitmap(D2D1::SizeU((UINT)w, (UINT)h), nullptr, 0, &props, &e.baked)))
                return false;
        }
    }

    dc_->SetTarget(e.baked.Get());
    dc_->BeginDraw();
    dc_->SetTransform(D2D1::Matrix3x2F::Identity());
    // 先铺不透明底，模糊结果按 alpha 叠上去：面板边缘糊到窗口外的透明区时
    // 会自然淡出成底色，不会发黑。
    dc_->Clear(e.spec.fallback.WithAlpha(1.f).D2D());
    Microsoft::WRL::ComPtr<ID2D1Image> out;
    e.tintFade->GetOutput(&out);
    dc_->DrawImage(out.Get(), D2D1::Point2F(0.f, 0.f),
                   D2D1::RectF(0.f, 0.f, (float)w, (float)h), D2D1_INTERPOLATION_MODE_LINEAR);
    if (e.spec.noiseOpacity > 0.f) {
        if (ID2D1BitmapBrush* nb = NoiseBrush()) {
            nb->SetOpacity(e.spec.noiseOpacity);
            nb->SetTransform(D2D1::Matrix3x2F::Identity());
            dc_->FillRectangle(D2D1::RectF(0.f, 0.f, (float)w, (float)h), nb);
        }
    }
    const HRESULT hr = dc_->EndDraw();
    dc_->SetTarget(nullptr);
    if (FAILED(hr)) {
        // 效果图配置错了只会安静地返回空图，落盘一行方便查
        FILE* f = _wfopen(L"xgui.log", L"a, ccs=UTF-8");
        if (f) { fwprintf(f, L"[acrylic] EndDraw hr=0x%08X %dx%d\n", (unsigned)hr, w, h); fclose(f); }
    }
    return SUCCEEDED(hr);
}

} // namespace xgui
