// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Rating.h"

#include "xgui/Shapes.h"

#include "Support.h"

#include <cstdio>

namespace xgui {

namespace {
constexpr int kVkLeft = 0x25;
constexpr int kVkUp = 0x26;
constexpr int kVkRight = 0x27;
constexpr int kVkDown = 0x28;
constexpr int kVkHome = 0x24;
constexpr int kVkEnd = 0x23;
} // namespace

RatingControl::RatingControl() : Control("rating") {
    A11y().role = "slider";
}

void RatingControl::SetMaxRating(int n) {
    stars_ = (std::max)(0, (std::min)(n, 20));
    if (value_ > stars_) value_ = stars_;
    Invalidate();
}

void RatingControl::SetValue(int v) {
    v = (std::max)(0, (std::min)(v, stars_));
    if (v == value_) return;
    value_ = v;
    char buf[24];
    snprintf(buf, sizeof(buf), "%d", value_);
    A11y().value = buf;
    Invalidate();
}

void RatingControl::Apply(int v) {
    v = (std::max)(0, (std::min)(v, stars_));
    if (v == value_) return;
    SetValue(v);
    if (onChanged_) onChanged_(v);
}

void RatingControl::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    colorEmpty_ = s.ColorOf("rating.star", Color::Hex(0xFF5C5C5C));
    colorFull_ = s.ColorOf("rating.star.filled", s.ColorOf("accent", Color::Hex(0xFF0F6CBD)));
    colorHover_ = s.ColorOf("rating.star.hover", colorFull_);
    colorDisabled_ = s.ColorOf("rating.star.disabled", Color::Hex(0xFFBDBDBD));
    focusRing_ = s.ColorOf("rating.focusRing", Color::Hex(0xFF1B1B1B));
    starSize_ = s.Number("rating.star.size", starSize_);
    gap_ = s.Number("rating.gap", gap_);
    iconFileRegular_ = s.TextOf("icon.file.regular", L"icons.ttf");
    iconFileFilled_ = s.TextOf("icon.file.filled", L"icons-filled.ttf");
    if (uint32_t cp = 0; s.Number("rating.glyph.empty", 0.f) > 0.f) {
        cp = (uint32_t)s.Number("rating.glyph.empty", (float)glyphEmpty_);
        if (cp) glyphEmpty_ = cp;
    }
}

Size RatingControl::Measure(const Size& available, Renderer* r) {
    (void)r;
    float w = stars_ * starSize_ + (stars_ > 1 ? (stars_ - 1) * gap_ : 0.f);
    return Size{ (std::min)(w, available.w), (std::min)(starSize_, available.h) };
}

Rect RatingControl::DamageBounds(const Renderer& renderer) const {
    // hover 时整排会放大 1.1 倍，脏区要跟着外扩
    return rect_.Inflate(starSize_ * 0.2f + 4.f);
}

int RatingControl::IndexAt(const Point& p) const {
    if (rect_.h <= 0.f) return -1;
    if (p.y < rect_.y - 4.f || p.y > rect_.B() + 4.f) return -1;
    for (int i = 0; i < stars_; ++i) {
        float x = rect_.x + i * (starSize_ + gap_);
        // 星与星之间的空隙算给左边的星，手感上更顺
        if (p.x >= x - gap_ * 0.5f && p.x < x + starSize_ + gap_ * 0.5f) return i + 1;
    }
    return -1;
}

void RatingControl::OnPointerMove(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    const int idx = IndexAt(p);
    if (dragging_ && idx > 0 && idx != value_) Apply(idx);
    if (idx != hover_) {
        hover_ = idx;
        Invalidate();
    }
}

void RatingControl::OnPointerDown(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    const int idx = IndexAt(p);
    if (idx <= 0) return;
    dragging_ = true;
    // 按下立刻生效（Fluent 是 down 就变，不等 up）
    if (clearEnabled_ && idx == value_) Apply(0);
    else Apply(idx);
}

void RatingControl::OnPointerUp(const Point&) {
    dragging_ = false;
}

void RatingControl::OnKeyDown(int vk) {
    if (HasState(ControlState::Disabled)) return;
    switch (vk) {
    case kVkLeft:
    case kVkDown: Apply(value_ - 1); break;
    case kVkRight:
    case kVkUp: Apply(value_ + 1); break;
    case kVkHome: Apply(0); break;
    case kVkEnd: Apply(stars_); break;
    default: break;
    }
}

void RatingControl::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty() || stars_ <= 0) return;
    const bool dis = HasState(ControlState::Disabled);
    const int shown = hover_ > 0 ? hover_ : value_;
    const bool focusing = HasState(ControlState::Focused) && FocusVisible();

    // 图标字体：filled 用于已选，regular 用于空心
    const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
    const std::wstring& fill = renderer.FamilyOfFile(iconFileFilled_);
    std::wstring famReg = reg.empty() ? fill : reg;
    std::wstring famFill = fill.empty() ? reg : fill;
    if (famReg.empty()) famReg = detail::PickIconFont(renderer, L"");
    if (famFill.empty()) famFill = famReg;

    for (int i = 0; i < stars_; ++i) {
        const bool on = (i + 1) <= shown;
        TextSpec g;
        g.family = on ? famFill : famReg;
        g.size = starSize_;
        std::wstring ch(1, (wchar_t)(on ? glyphFull_ : glyphEmpty_));
        uint32_t h = renderer.AddText(ch, g, starSize_);
        Rect b = renderer.TextBounds(h);
        float cx = rect_.x + i * (starSize_ + gap_) + starSize_ * 0.5f;
        float cy = rect_.y + rect_.h * 0.5f;

        // 预览时整排微放大，靠"最后一颗"收缩出弹性
        float scale = 1.f;
        if (!dis && hover_ > 0 && (i + 1) <= hover_) scale = 1.08f;
        if (scale != 1.f) dl.PushTransform(scale, scale, Point(cx, cy));

        Color c = dis ? colorDisabled_ : (hover_ > 0 ? colorHover_ : (on ? colorFull_ : colorEmpty_));
        if (on && !dis && hover_ <= 0) c = colorFull_;
        dl.Text(h, Rect(cx - b.w * 0.5f, cy - b.h * 0.5f, b.w, b.h), c);
        if (scale != 1.f) dl.PopTransform();
    }

    if (focusing) {
        dl.StrokeRound(rect_.Inflate(3.f), EffectiveRadius(4.f, rect_.w, rect_.h) + 3.f, 2.f,
                       focusRing_);
    }
}

} // namespace xgui
