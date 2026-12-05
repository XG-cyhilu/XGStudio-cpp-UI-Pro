// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Acrylic：磨砂玻璃，用于浮层、菜单、对话框这类"离面"的控件。
// 输入是本帧之前已经画好的画面，所以每次重绘都要重新取一次快照——
// 但整帧只取一次、只糊一次，和材质控件数量无关。

#pragma once

#include "xgui/Materials/Material.h"

namespace xgui {

// 数值取自 Fluent 2 的 Acrylic 主题资源：
//   浅色 tint #FCFCFC / 0.00 / luminosity 0.85
//   深色 tint #2C2C2C / 0.15 / luminosity 0.96
// tint 权重几乎为零是故意的：视觉上几乎全靠 luminosity 那一层，
// 它保留背景的色相，只压掉明暗结构。
MaterialSpec AcrylicSpec(bool dark);

// 无模糊变体：模糊不可得（远程桌面、老显卡）或单帧材质块过多时退到这条。
MaterialSpec AcrylicPlainSpec(bool dark);

} // namespace xgui
