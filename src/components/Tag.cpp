// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Tag.h"

#include "xgui/Renderer.h"
#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

Tag::Tag() : Control("tag") {
    spec_.size = 12.f;
    spec_.weight = 400;
    SetDismissGlyph(0xE711);   // MDL2/Fluent 的 Cancel
}

void Tag::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("bg", Color::Hex(0xFFF0F0F0));
    bgHover_ = s.ColorOf("bg.hover", bg_);
    bgSelected_ = s.ColorOf("bg.selected", Color::Hex(0xFFE0EBF5));
    fg_ = s.ColorOf("fg", Color::Hex(0xFF1B1B1B));
    fgOnSelected_ = s.ColorOf("fg.selected", fg_);
    radius_ = s.Number("radius", radius_);
    padH_ = s.Number("paddingH", padH_);
    gap_ = s.Number("gap", gap_);
    glyphSize_ = s.Number("glyph.size", glyphSize_);
    spec_.size = s.Number("font.size", spec_.size);
}

Size Tag::Measure(const Size& available, Renderer* r) {
    if (!r) return Size{ 60.f, 22.f };
    uint32_t h = r->AddText(text_, spec_, 1e5f);
    Rect b = r->TextBounds(h);
    float w = b.w + padH_ * 2.f;
    float minH = b.h + 4.f;
    if (dismissible_) w += gap_ + glyphSize_;
    return Size{ (std::min)(w, available.w), minH };
}

void Tag::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    bool sel = HasState(ControlState::Selected);
    // 悬停底色跟着光标进出淡入淡出，和按钮家族一个手感
    const float hovT = HoverT();
    Color bg = bg_;
    if (sel) {
        bg = bgSelected_;
    } else if (hovT > 0.01f) {
        bg = bg_.Mix(bgHover_, hovT);
    }
    Color fg = HasState(ControlState::Disabled) ? detail::DisabledForeground(GetTheme() && GetTheme()->Dark())
                                               : (sel ? fgOnSelected_ : fg_);

    float radius = EffectiveRadius(radius_, rect_.w, rect_.h);
    dl.FillRound(rect_, radius, bg);

    float textW = rect_.w - padH_ * 2.f - (dismissible_ ? gap_ + glyphSize_ : 0.f);
    if (textW > 0.f) {
        uint32_t h = renderer.AddText(text_, spec_, textW);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(rect_.x + padH_, detail::CenterY(rect_, b.h), textW, b.h), fg);
    }

    if (dismissible_ && !dismissGlyph_.empty()) {
        TextSpec g;
        g.family = detail::PickIconFont(renderer, L"");
        g.size = glyphSize_;
        g.align = 1;
        uint32_t gh = renderer.AddText(dismissGlyph_, g, glyphSize_ * 2.f);
        Rect gb = renderer.TextBounds(gh);
        dl.Text(gh, Rect(rect_.R() - padH_ - glyphSize_, detail::CenterY(rect_, gb.h),
                         glyphSize_, gb.h), fg);
    }
}

} // namespace xgui
