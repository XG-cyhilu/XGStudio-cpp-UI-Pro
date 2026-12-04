// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 主色派生：给一个 accent，生成 hover/pressed/selected/subtle/border/disabled
// 以及 on-accent、focus ring 和色阶。用 OKLab（感知均匀），比 HSL 揉出来的色阶更不容易脏。
// 所有结果都是普通 Color，工具和组件都能直接用。

#pragma once

#include "xgui/Types.h"

namespace xgui {

struct AccentPalette {
    Color rest;
    Color hover;
    Color pressed;
    Color selected;     // 列表选中的浅底
    Color subtle;       // 极浅背景（卡片/信息条）
    Color border;       // 描边
    Color disabled;
    Color onAccent;     // 压在 accent 上的文字
    Color focusRing;

    Color tints[8];     // 由深到浅的背景档
    Color shades[5];    // 由浅到深的强调档

    // 对比度（WCAG 2.1，1..21）
    float restOnSurface = 0.f;
    float onAccentContrast = 0.f;
    float disabledOnSurface = 0.f;
};

// surface 用来算对比度，也决定 selected/subtle 往哪边偏（浅色主题往亮走，深色往暗走）
AccentPalette DeriveAccent(const Color& accent, const Color& surface = Color::Hex(0xFFF3F3F3));
// 深色主题版本
AccentPalette DeriveAccentDark(const Color& accent, const Color& surface = Color::Hex(0xFF202020));

// WCAG 相对亮度与对比度
float RelativeLuminance(const Color& c);
float ContrastRatio(const Color& a, const Color& b);

// 便捷：把 #RRGGBB / #AARRGGBB / r,g,b 解析成 Color（工具与 xml 都用它）
bool ParseColor(const char* text, Color* out);

} // namespace xgui
