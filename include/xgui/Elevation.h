// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 升降（elevation）换算。规范里的档位 n 是环境阴影的 blur 直径：
// 2 / 4 / 8 / 16 / 28 / 64，每档由 key（锐边）+ ambient（柔散）两层叠加。

#pragma once

#include "xgui/ShadowTypes.h"

namespace xgui {

// n 取 2/4/8/16/28/64。n >= 28 走高海拔表（更重的 key、更散的环境光）。
ShadowSpec Elevation(float n, bool dark = false);

// 彩色表面：同样档位，但按表面亮度重算不透明度，避免"白底上阴影看不出来、
// 深色底上阴影糊成一片"。规范用 luminosity equation 定 key / ambient 两档。
ShadowSpec ElevationOnSurface(float n, const Color& surface, bool dark = false);

// 表面亮度 0..255：0.2126R + 0.7152G + 0.0722B
float SurfaceLuminance(const Color& c);

// 彩色表面上两层阴影的不透明度（规范：Round(42-0.116L) / Round(34-0.09L)）
float ShadowOpacityKey(float luminance);
float ShadowOpacityAmbient(float luminance);

} // namespace xgui
