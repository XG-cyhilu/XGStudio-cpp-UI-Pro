// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Rating.h"

#include "Support.h"

namespace xgui {

Rating::Rating() : Control("rating") {}

void Rating::SetValue(int v) {
    value_ = (v < 0) ? 0 : (v > max_ ? max_ : v);
}

void Rating::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    starOn_ = s.ColorOf("rating.star.on", Color::Hex(0xFF0F6CBD));
    starOnHover_ = s.ColorOf("rating.star.on.hover", Color::Hex(0xFF115EA3));
    starOff_ = s.ColorOf("rating.star", Color::Hex(0xFF5C5C5C));
    starOffHover_ = s.ColorOf("rating.star.hover", Color::Hex(0xFF1B1B1B));
    starDisabled_ = s.ColorOf("rating.star.disabled", Color::Hex(0xFFBDBDBD));
    starSize_ = s.Number("rating.star.size", starSize_);
    gap_ = s.Number("rating.gap", gap_);
    iconFileRegular_ = s.TextOf("rating.icon.file.regular", L"icons.ttf");
    iconFileFilled_ = s.TextOf("rating.icon.file.filled", L"icons-filled.ttf");
}

Size Rating::Measure(const Size& available, Renderer*) {
    float w = max_ * starSize_ + (max_ - 1) * gap_;
    return Size{ (std::min)(w, available.w), (std::min)(starSize_ * 1.2f, available.h) };
}

int Rating::IndexAt(float x) const {
    if (rect_.Empty()) return 0;
    float step = starSize_ + gap_;
    int idx = (int)((x - rect_.x) / step) + 1;
    return idx < 0 ? 0 : (idx > max_ ? max_ : idx);
}

void Rating::OnPointerMove(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    int h = IndexAt(p.x);
    if (h == hover_) return;
    hover_ = h;
}

void Rating::OnPointerUp(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    SetValue(IndexAt(p.x));
    hover_ = value_;
    if (onChange_) onChange_(value_);
}

void Rating::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    bool hov = HasState(ControlState::Hovered);
    int shown = (hover_ > 0) ? hover_ : value_;
    // 悬停色淡入，别整排星星瞬间变色
    const float hovT = dis ? 0.f : HoverT();
    const Color onColor = starOn_.Mix(starOnHover_, hovT);
    const Color offColor = starOff_.Mix(starOffHover_, hovT);

    // 选中星用 Filled 字体，未选中星用 Regular 字体 —— 两套码位不通用，
    // 拿 Filled 字体的族名去画 Regular 码位会出豆腐块。
    const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
    const std::wstring& fill = renderer.FamilyOfFile(iconFileFilled_);
    bool iconMode = glyphOn_ != 0 && !reg.empty();

    TextSpec specOn, specOff;
    specOn.size = specOff.size = starSize_;
    specOn.weight = specOff.weight = 400;
    specOn.align = specOff.align = 1;
    if (iconMode) {
        specOn.family = fill.empty() ? reg : fill;
        specOff.family = reg;
    } else {
        specOn.family = specOff.family = L"Segoe UI Symbol";
    }

    float x = rect_.x;
    for (int i = 1; i <= max_; ++i) {
        bool on = i <= shown;
        Color c = dis ? starDisabled_ : (on ? onColor : offColor);
        std::wstring g;
        const TextSpec* sp = on ? &specOn : &specOff;
        if (iconMode) {
            uint32_t cp = on ? glyphOn_ : (glyphOff_ ? glyphOff_ : glyphOn_);
            g.assign(1, (wchar_t)cp);
        } else {
            g = on ? L"\u2605" : L"\u2606";
        }
        uint32_t h = renderer.AddText(g, *sp, starSize_ * 2.f);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(x, rect_.CY() - b.h * 0.5f, starSize_, b.h), c);
        x += starSize_ + gap_;
    }
}

} // namespace xgui
