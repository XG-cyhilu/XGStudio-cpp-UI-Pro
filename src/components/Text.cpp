// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Text.h"

#include "xgui/Renderer.h"

#include "Support.h"

namespace xgui {

Text::Text() : Control("text") {
    spec_.size = 14.f;
    spec_.weight = 400;
}

void Text::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    cPrimary_ = s.ColorOf("primary", Color::Hex(0xFF1B1B1B));
    cSecondary_ = s.ColorOf("secondary", Color::Hex(0xFF5C5C5C));
    cDisabled_ = s.ColorOf("disabled", Color::Hex(0xFFBDBDBD));
    if (fontFromToken_) {
        spec_.family = s.TextOf("font.family", spec_.family.c_str());
        spec_.size = s.Number("font.size", spec_.size);
        spec_.weight = (int)s.Number("font.weight", (float)spec_.weight);
    }
}

Size Text::Measure(const Size& available, Renderer* renderer) {
    if (!renderer) return Size{ available.w, spec_.size * 1.5f };
    float maxW = spec_.wrap ? available.w : (maxWidth_ > 0.f ? maxWidth_ : 1e6f);
    uint32_t h = renderer->AddText(text_, spec_, maxW);
    Rect b = renderer->TextBounds(h);
    float w = spec_.wrap ? available.w : (std::min)(b.w, available.w);
    return Size{ w, b.h };
}

void Text::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    if (text_.empty() || rect_.Empty()) return;
    Color c = HasState(ControlState::Disabled) ? cDisabled_
                                               : (secondary_ ? cSecondary_ : cPrimary_);
    uint32_t handle = renderer.AddText(text_, spec_, rect_.w);
    Rect b = renderer.TextBounds(handle);
    float y = detail::CenterY(rect_, b.h);
    dl.Text(handle, Rect(rect_.x, y, rect_.w, b.h), c);
}

} // namespace xgui
