// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Link.h"

#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

Link::Link() : Control("link") {
    A11y().role = "hyperlink";
}

void Link::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (onPress_) onPress_();
}

void Link::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    fg_ = s.ColorOf("link.fg", Color::Hex(0xFF0F6CBD));
    fgHover_ = s.ColorOf("link.fg.hover", Color::Hex(0xFF115EA3));
    fgVisited_ = s.ColorOf("link.fg.visited", Color::Hex(0xFF6B4FA0));
    fgDisabled_ = s.ColorOf("link.fg.disabled", Color::Hex(0xFFBDBDBD));
    focusRing_ = s.ColorOf("link.focusRing", s.ColorOf("accent", Color::Hex(0xFF0F6CBD)));
    underline_ = s.Number("link.underline", underline_);
    iconSize_ = s.Number("link.icon.size", iconSize_);
    gap_ = s.Number("link.gap", gap_);
    padH_ = s.Number("link.paddingH", padH_);
    radius_ = s.Number("link.radius", radius_);
    iconFile_ = s.TextOf("icon.file.regular", L"icons.ttf");
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    if (spec_.size <= 0.f) spec_.size = 14.f;
    spec_.size = s.Number("link.font.size", spec_.size);
    spec_.weight = (int)s.Number("link.font.weight", 400.0);
    spec_.lineHeight = s.Number("link.font.line", 20.0);
}

Size Link::Measure(const Size& available, Renderer* renderer) {
    float iconW = glyph_ ? iconSize_ + gap_ : 0.f;
    if (!renderer) return Size{ (std::min)(spec_.size * 4.f + iconW, available.w), spec_.lineHeight };
    Rect b = renderer->TextBounds(renderer->AddText(text_, spec_, 1e6f));
    float w = b.w + iconW + padH_ * 2.f;
    return Size{ (std::min)(w, available.w), (std::max)(b.h, iconSize_) };
}

void Link::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (text_.empty() || rect_.Empty()) return;

    const bool dis = HasState(ControlState::Disabled);
    const bool foc = HasState(ControlState::Focused) && FocusVisible();
    const float hovT = dis ? 0.f : (foc ? 1.f : HoverT());
    const Color base = visited_ ? fgVisited_ : fg_;
    Color c = dis ? fgDisabled_ : base.Mix(fgHover_, hovT);

    uint32_t h = renderer.AddText(text_, spec_, 1e6f);
    Rect b = renderer.TextBounds(h);

    float x = rect_.x + padH_;
    float cy = rect_.CY();
    float contentW = b.w;
    if (glyph_) {
        TextSpec g;
        g.family = renderer.FamilyOfFile(iconFile_);
        if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
        g.size = iconSize_;
        std::wstring ch(1, (wchar_t)glyph_);
        uint32_t gh = renderer.AddText(ch, g, iconSize_);
        Rect gb = renderer.TextBounds(gh);
        dl.Text(gh, Rect(x, cy - gb.h * 0.5f, gb.w, gb.h), c);
        x += iconSize_ + gap_;
        contentW += iconSize_ + gap_;
    }
    Rect box(x, cy - b.h * 0.5f, b.w, b.h);
    dl.Text(h, box, c);

    // 下划线：悬停从左往右长出来；键盘焦点直接给一条满宽的线
    if (!dis && hovT > 0.01f) {
        float w = foc ? b.w : b.w * hovT;
        float y = std::floor(box.y + box.h - 1.f) + 0.5f;
        dl.Line(Point(box.x, y), Point(box.x + w, y), underline_, c);
    }
    // 键盘焦点：整块一个细圆角描边（HyperlinkButton 的焦点是外框，不是文字线）
    if (foc) {
        dl.StrokeRound(rect_.Inflate(1.f), EffectiveRadius(radius_ + 1.f, rect_.w, rect_.h), 1.f,
                       focusRing_);
    }
}

} // namespace xgui
