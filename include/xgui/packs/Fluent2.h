// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Fluent 2 预设包。这里写的全部是 Origin::Preset，属于最低优先级参考值，
// xml 和代码声明都能覆盖。删掉这个包，核心照样能编译运行。

#pragma once

#include "xgui/Export.h"
#include "xgui/Theme.h"

namespace xgui {

XGUI_API void ApplyFluent2(Theme& theme);

// 深色版：先按浅色铺一遍（几何、字号两份共用），再把颜色整体换掉。
// 同 Origin 后写覆盖前写，所以浅色 -> 深色 -> 浅色来回切都是确定的。
XGUI_API void ApplyFluent2Dark(Theme& theme);

} // namespace xgui
