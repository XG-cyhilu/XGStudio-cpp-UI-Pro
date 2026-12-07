// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 间距令牌。Fluent 2 的间距是一套固定阶梯（4 的倍数），控件内边距、卡片间距、
// 段落间隔全从这里取，别再随手写 7 / 11 / 15 —— 那种数值单看没毛病，
// 一页里混上三四个，整页的呼吸感就散了。
//
// 阶梯照 WinUI 的 spacing tokens：
//   XXSmall 2 · XSmall 4 · Small 8 · Medium 12 · Large 16 · XLarge 24 · XXLarge 32
//
// 用法：
//   panel->SetPadding(Insets(gap::Large));          // 四边 16
//   panel->SetPadding(Insets(gap::Large, gap::Small, gap::Large, gap::Small));
//   grid->SetGap(gap::Small, gap::Small);

#pragma once

#include "xgui/Types.h"

namespace xgui {
namespace gap {

constexpr float None = 0.f;
constexpr float XXSmall = 2.f;   // 图标与文字的缝
constexpr float XSmall = 4.f;    // 紧凑控件内部
constexpr float Small = 8.f;     // 控件之间
constexpr float Medium = 12.f;   // 卡片内部
constexpr float Large = 16.f;    // 卡片之间、段落之间
constexpr float XLarge = 24.f;   // 区块之间
constexpr float XXLarge = 32.f;  // 页面边距

// 常见组合，省得每次写四个数
inline Insets PadSmall() { return Insets(Small); }
inline Insets PadMedium() { return Insets(Medium); }
inline Insets PadLarge() { return Insets(Large); }

} // namespace gap
} // namespace xgui
