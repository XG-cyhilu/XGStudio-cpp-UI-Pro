// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Link.h"

namespace xgui {

Link::Link() : Control("link") {}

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
    underline_ = s.Number("link.underline", underline_);
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    spec_.size = s.Number("link.font.size", 14.0);
    spec_.weight = (int)s.Number("link.font.weight", 400.0);
    spec_.lineHeight = s.Number("link.font.line", 20.0);
}

Size Link::Measure(const Size& available, Renderer* renderer) {
    if (!renderer) return Size{ (std::min)(spec_.size * 4.f, available.w), spec_.lineHeight };
    Rect b = renderer->TextBounds(renderer->AddText(text_, spec_, 1e6f));
    return Size{ (std::min)(b.w, available.w), b.h };
}

void Link::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (text_.empty() || rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    bool foc = HasState(ControlState::Focused);
    // 悬停色淡入；焦点态视作满悬停
    float hovT = dis ? 0.f : (foc ? 1.f : HoverT());
    Color c = dis ? fgDisabled_ : fg_.Mix(fgHover_, hovT);

    uint32_t h = renderer.AddText(text_, spec_, 1e6f);
    Rect b = renderer.TextBounds(h);
    Rect box(rect_.x, rect_.y + (rect_.h - b.h) * 0.5f, b.w, b.h);
    dl.Text(h, box, c);

    // 下划线从左往右长出来
    if (hovT > 0.01f && !dis) {
        dl.Line(Point(box.x, box.y + box.h - 1.f), Point(box.x + b.w * hovT, box.y + box.h - 1.f),
                underline_, c);
    }
}

} // namespace xgui
