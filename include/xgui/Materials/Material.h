// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 材质：Mica（含 Alt）与 Acrylic 的参数描述。
// 这里只有数据，不带任何渲染资源——真正的 effect 链和烘焙在渲染器里。
//
// 配方参考两份实现：
//   D:\dev\GitHubClone\d2d-mica
//   microsoft-ui-xaml\controls\dev\Materials\Acrylic
//
//   backdrop（先 Clear 不透明底）
//     -> GaussianBlur
//     -> CrossFade(Flood(tint 色), 上一步, weight = tintOpacity)
//     -> Noise 平铺 @ noiseOpacity（Mica 在绘制时铺，Acrylic 烘进图里）
//
// 参考实现用的是 Blend LUMINOSITY + Blend COLOR，但 Direct2D 的 Blend 不吃输入 alpha、
// LUMINOSITY 会把深色高饱和背景 clip 成脏色，所以这里只留一层线性插值。
// 两条硬约束：
//  1) 模糊前必须垫不透明底，否则等于跟透明混合，糊了个寂寞；
//  2) 权重交给 CrossFade，注意它的 WEIGHT 是第一个输入的权重（与文档相反）。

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

    // 染色：按 tintOpacity 往这个颜色淡入，同时把底图的明暗对比压掉同样的比例
    Color tint = Color::White();
    float tintOpacity = 0.f;

    // 底图先去饱和再染色。Win11 的 Mica 只剩一点点壁纸色调，靠的就是这一步：
    // 1 = 原样，0 = 全灰。Acrylic 更接近"模糊玻璃"，可以给高一点。
    float saturation = 1.f;
    // 亮度归一：先把壁纸的明暗压平、再整体抬（压）到主题色的量级，最后才往 tint 淡入。
    // 只做乘法不够——壁纸的亮部和暗部差好几倍，乘完不是一片白就是一片黑。
    // out = in * lumScale + lumOffset（0..1）
    float lumScale = 1.f;
    float lumOffset = 0.f;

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
    h = h * 1000003u + q(s.blurSigma);
    h = h * 1000003u + q(s.noiseOpacity);
    h = h * 1000003u + q(s.saturation);
    h = h * 1000003u + q(s.lumScale);
    h = h * 1000003u + q(s.lumOffset);
    h = h * 1000003u + s.tint.Key();
    h = h * 1000003u + s.fallback.Key();
    h = h * 1000003u + (uint32_t)(s.bakeWidth + 0.5f);
    return h;
}

} // namespace xgui
