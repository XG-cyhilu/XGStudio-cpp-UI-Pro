// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Mica Alt：选项卡式窗口的变体。配方与 Mica 完全一致，唯一的区别是
// tint 更淡，让壁纸的色更明显地透出来，用来区分"窗口底"和"内容区"。
// 所以这里只有参数，烘焙直接复用 Mica 的那条路径。

#include "xgui/Materials/MicaAlt/MicaAlt.h"

namespace xgui {

MaterialSpec MicaAltSpec(bool dark) {
    MaterialSpec s;
    s.kind = MaterialKind::MicaAlt;
    s.tint = dark ? Color::Hex(0xFF202020) : Color::Hex(0xFFF3F3F3);
    s.tintOpacity = dark ? 0.65f : 0.35f;   // 比 Mica 淡一档
    s.luminosity = s.tint;
    s.luminosityOpacity = 1.0f;
    s.blurSigma = 9.f;
    s.noiseOpacity = 0.02f;
    s.fallback = dark ? Color::Hex(0xFF272727) : Color::Hex(0xFFF9F9F9);
    s.bakeWidth = 640.f;
    return s;
}

} // namespace xgui
