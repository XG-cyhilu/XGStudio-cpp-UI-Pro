// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Acrylic 的输入：本帧开始前已经画好的画面。
//
// 和 WinUI 的 BackdropBrush 相比少了一件事：我们自己要先把那块画面糊出来。
// 这里直接把场景纹理当模糊源，糊完写进 Acrylic 那张独立纹理，
// 所以 Mica 和面板可以同框互不覆盖。

#include "xgui/Materials/Acrylic/Acrylic.h"

#include "xgui/Renderer.h"

#include "d3d/RenderCore.h"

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

// 整张客户区糊一次。面板小的时候多糊了一点，但省掉了子区域拷贝和 uv 换算，
// 而且四分之一尺寸上跑两 pass，成本是亚毫秒级。
bool Renderer::BakeAcrylic(const MaterialSpec& spec, const Rect& area) {
    if (!core_ || !core_->Ready()) return false;
    ID3D11ShaderResourceView* scene = core_->SceneSRV();
    if (!scene) return false;

    const float scale = Scale() > 0.f ? Scale() : 1.f;
    const float sigma = (std::max)(0.f, spec.blurSigma * scale);
    (void)area;

    if (!core_->BakeMaterialPass(scene, pxW_, pxH_, sigma, true)) return false;
    acrylicRegion_ = ClientRect();
    return true;
}

} // namespace xgui
