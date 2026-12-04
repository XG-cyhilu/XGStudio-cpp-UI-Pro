// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 形状与圆角。规范：矩形默认 4px；小于 32px 的形状收到 2px；
// 大组件 8px，特大 12px，圆形 50%。

#pragma once

#include "xgui/Types.h"

namespace xgui {

constexpr float kRadiusNone = 0.f;
constexpr float kRadiusSmall = 2.f;      // 小徽标
constexpr float kRadiusMedium = 4.f;     // 按钮、下拉
constexpr float kRadiusLarge = 8.f;      // 大按钮
constexpr float kRadiusXLarge = 12.f;    // 浮层、popover
constexpr float kRadiusCircle = 999.f;   // 由绘制时收成半高

// 实际可用的圆角：不超过半高；某个方向不足 32 DIP 时收到 2 DIP。
inline float EffectiveRadius(float radius, float w, float h) {
    float limit = (std::min)(w, h) * 0.5f;
    if (w < 32.f || h < 32.f) radius = (std::min)(radius, kRadiusSmall);
    return (std::min)(radius, limit);
}

} // namespace xgui
