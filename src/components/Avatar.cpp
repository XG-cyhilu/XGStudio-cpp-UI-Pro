// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Avatar.h"

#include "xgui/Renderer.h"

#include "Support.h"

namespace xgui {

Avatar::Avatar() : Control("avatar") {
    spec_.size = 14.f;
    spec_.weight = 600;
    spec_.align = 1;
}

void Avatar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    fg_ = s.ColorOf("fg", Color::Hex(0xFFFFFFFF));
    size_ = s.Number("size", size_);
    squareRadius_ = s.Number("radius", squareRadius_);
    spec_.size = s.Number("font.size", spec_.size);
    spec_.weight = (int)s.Number("font.weight", (float)spec_.weight);
    if (bgFromToken_) bg_ = s.ColorOf("bg", Color::Hex(0xFF0F6CBD));
}

Size Avatar::Measure(const Size& available, Renderer* r) {
    (void)r;
    float box = (std::min)(size_, (std::min)(available.w, available.h));
    return Size{ box, box };
}

void Avatar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    float radius = circle_ ? rect_.h * 0.5f : (std::min)(squareRadius_, rect_.h * 0.5f);
    dl.FillRound(rect_, radius, bg_);

    if (initials_.empty()) return;
    uint32_t h = renderer.AddText(initials_, spec_, rect_.w);
    Rect b = renderer.TextBounds(h);
    dl.Text(h, Rect(rect_.x, detail::CenterY(rect_, b.h), rect_.w, b.h), fg_);
}

} // namespace xgui
