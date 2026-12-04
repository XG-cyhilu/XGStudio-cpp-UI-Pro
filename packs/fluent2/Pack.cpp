// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/packs/Fluent2.h"

namespace xgui {

void ApplyFluent2(Theme& theme) {
    const Origin P = Origin::Preset;

    // 表面与文本（浅色主题参考值）
    theme.SetColor("surface.base", Color::Hex(0xFFF3F3F3), P);
    theme.SetColor("surface.card", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("surface.overlay", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("surface.accent", Color::Hex(0xFF0F6CBD), P);

    theme.SetColor("text.primary", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("text.secondary", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("text.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("text.onAccent", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("stroke.subtle", Color::Hex(0xFFE0E0E0), P);
    theme.SetColor("focus.ring", Color::Hex(0xFF0F6CBD), P);

    // 圆角：默认偏小，但每一项都是可覆盖的变量
    theme.SetNumber("radius.control", 2.0, P);
    theme.SetNumber("radius.card", 4.0, P);
    theme.SetNumber("radius.overlay", 8.0, P);
    theme.SetNumber("radius.pill", 999.0, P);

    // 组件级圆角
    theme.SetNumber("button.radius", 2.0, P);
    theme.SetNumber("input.radius", 2.0, P);
    theme.SetNumber("card.radius", 4.0, P);
    theme.SetNumber("dialog.radius", 8.0, P);
    theme.SetNumber("badge.radius", 999.0, P);
    theme.SetNumber("tag.radius", 4.0, P);

    theme.SetNumber("stroke.width", 1.0, P);

    // 动效时长（毫秒）
    theme.SetNumber("core.motion.fast", 150.0, P);
    theme.SetNumber("core.motion.normal", 300.0, P);
    theme.SetNumber("core.motion.slow", 500.0, P);

    // 字体
    theme.SetText("core.font.family", L"Segoe UI Variable Text", P);
    theme.SetNumber("core.font.size", 14.0, P);
    theme.SetNumber("core.font.weight", 400.0, P);

    // 阴影参考值：sigma 与 offset 分开暴露，使用者可以整体重定义
    theme.SetNumber("shadow.rest.sigma", 2.0, P);
    theme.SetNumber("shadow.rest.dy", 1.0, P);
    theme.SetNumber("shadow.hover.sigma", 12.0, P);
    theme.SetNumber("shadow.hover.dy", 4.0, P);
    theme.SetNumber("shadow.overlay.sigma", 24.0, P);
    theme.SetNumber("shadow.overlay.dy", 8.0, P);
    theme.SetColor("shadow.color", Color::Hex(0x1A000000), P);
}

} // namespace xgui
