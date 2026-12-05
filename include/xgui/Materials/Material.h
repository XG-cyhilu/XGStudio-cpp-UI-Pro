// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 材质：Mica（含 Alt）与 Acrylic 的参数描述。
// 这里只有数据，不带任何渲染资源——真正的 effect 链和烘焙在渲染器里。
//
// 配方来自两份参考实现：
//   D:\dev\GitHubClone\d2d-mica
//   microsoft-ui-xaml\controls\dev\Materials\Acrylic
//
//   backdrop（先 SOURCE_OVER 到不透明底）
//     -> GaussianBlur
//     -> Blend LUMINOSITY(上一步, Flood(亮度色 @ luminosityOpacity))
//     -> Blend COLOR(上一步, Flood(tint 色 @ tintOpacity))
//     -> Composite SOURCE_OVER(上一步, Noise 平铺 @ noiseOpacity)
//
// 两条硬约束：
//  1) 模糊前必须垫不透明底，否则等于跟透明混合，糊了个寂寞；
//  2) 先 LUMINOSITY 后 COLOR，反了会把阴影和深色块透出来。

#pragma once

#include "xgui/Types.h"

#include <cstdint>

namespace xgui {

enum class MaterialKind : uint8_t {
    Solid,     // 纯色，不参与合成，只用作降级
    Mica,      // 壁纸色调做窗口底，静态烘焙
    MicaAlt,   // Mica 的选项卡变体，壁纸色更明显
    Acrylic,   // 实时 backdrop 模糊，控件级
};

struct MaterialSpec {
    MaterialKind kind = MaterialKind::Solid;

    // 染色层：先用它的亮度压平背景明暗，再用它的色相染回去
    Color tint = Color::White();
    float tintOpacity = 0.f;
    Color luminosity = Color::White();
    float luminosityOpacity = 1.f;

    // 模糊。0 表示不糊，只叠色（Acrylic 在某些环境下会退化成这个）
    float blurSigma = 0.f;
    float noiseOpacity = 0.02f;

    // 降级用：模糊不可得时直接铺这个颜色
    Color fallback = Color::White();

    // Mica 烘焙分辨率（像素）。与窗口尺寸无关，绘制时拉伸铺满，
    // 所以窗口缩放不需要重烘，只是 dest 变。
    float bakeWidth = 640.f;
};

// 规格转成可比较的键，供 AddMaterial 做哈希缓存
inline uint32_t MaterialKeyHash(const MaterialSpec& s) {
    auto q = [](float v) { return (uint32_t)(Clampf(v, 0.f, 8.f) * 1000.f + 0.5f); };
    uint32_t h = (uint32_t)s.kind;
    h = h * 1000003u + q(s.tintOpacity);
    h = h * 1000003u + q(s.luminosityOpacity);
    h = h * 1000003u + q(s.blurSigma);
    h = h * 1000003u + q(s.noiseOpacity);
    h = h * 1000003u + s.tint.Key();
    h = h * 1000003u + s.luminosity.Key();
    h = h * 1000003u + s.fallback.Key();
    h = h * 1000003u + (uint32_t)(s.bakeWidth + 0.5f);
    return h;
}

} // namespace xgui
