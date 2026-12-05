// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Mica：拿桌面壁纸的色调做窗口基础层。
// 与 WinUI 不同的是这里完全自绘（不依赖 DWMWA_SYSTEMBACKDROP_TYPE），
// 好处是 Win10 也能用，而且 Acrylic 抓 backdrop 时能抓到这层像素。

#pragma once

#include "xgui/Materials/Material.h"

namespace xgui {

// dark 决定 tint / 亮度色。数值取自 Fluent 2 的 Mica 主题资源：
//   浅色 tint #F3F3F3 / 0.50，深色 #202020 / 0.80，luminosity 恒为 1.0
MaterialSpec MicaSpec(bool dark);

// 离屏/自检用：不读壁纸，直接给一张纯色底再加噪声。
// 壁纸读不到时（纯色桌面、远程会话）Mica 也会退到这条路。
MaterialSpec MicaFallbackSpec(bool dark, const Color& desktopColor);

} // namespace xgui
