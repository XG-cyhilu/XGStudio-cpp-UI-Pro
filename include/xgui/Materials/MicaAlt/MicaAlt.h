// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Mica Alt：Mica 的选项卡变体。合成配方完全一样，只把 tint 调淡，
// 让壁纸的色更明显地透出来（带标签页的窗口用它区分层级）。

#pragma once

#include "xgui/Materials/Material.h"

namespace xgui {

//   浅色 tint #F3F3F3 / 0.35，深色 #202020 / 0.65，luminosity 1.0
MaterialSpec MicaAltSpec(bool dark);

} // namespace xgui
