// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Checkbox.h"

#include "xgui/Shapes.h"

namespace xgui {

Checkbox::Checkbox() : Control("checkbox") {
    SetElevationMotion(90.f);
}

void Checkbox::SetChecked(bool on) {
    SetStateBit(ControlState::Checked, on);
    if (on) indeterminate_ = false;
}

void Checkbox::Toggle() {
    if (indeterminate_) {
        indeterminate_ = false;
        SetStateBit(ControlState::Checked, true);
    } else {
        SetStateBit(ControlState::Checked, !HasState(ControlState::Checked));
    }
    if (onChange_) onChange_(Checked());
}

void Checkbox::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    Toggle();
}

void Checkbox::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    boxBg_ = s.ColorOf("checkbox.bg", Color::Hex(0xFFFFFFFF));
    boxBgHover_ = s.ColorOf("checkbox.bg.hover", Color::Hex(0xFFF5F5F5));
    boxBgPressed_ = s.ColorOf("checkbox.bg.pressed", Color::Hex(0xFFEBEBEB));
    boxBgChecked_ = s.ColorOf("checkbox.bg.checked", Color::Hex(0xFF0F6CBD));
    boxBgDisabled_ = s.ColorOf("checkbox.bg.disabled", Color::Hex(0xFFF0F0F0));
    boxBorder_ = s.ColorOf("checkbox.border", Color::Hex(0xFF868686));
    boxBorderHover_ = s.ColorOf("checkbox.border.hover", Color::Hex(0xFF5C5C5C));
    boxBorderDisabled_ = s.ColorOf("checkbox.border.disabled", Color::Hex(0xFFD6D6D6));
    checkColor_ = s.ColorOf("checkbox.check.color", Color::Hex(0xFFFFFFFF));
    labelColor_ = s.ColorOf("checkbox.fg", Color::Hex(0xFF1B1B1B));
    labelDisabled_ = s.ColorOf("checkbox.fg.disabled", Color::Hex(0xFFBDBDBD));
    focusRing_ = s.ColorOf("checkbox.focusRing", Color::Hex(0xFF1B1B1B));
    boxSize_ = s.Number("checkbox.box.size", boxSize_);
    gap_ = s.Number("checkbox.gap", gap_);
    radius_ = s.Number("checkbox.radius", radius_);
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    spec_.size = s.Number("checkbox.font.size", 14.0);
    spec_.lineHeight = s.Number("checkbox.font.line", 20.0);
}

Size Checkbox::Measure(const Size& available, Renderer* renderer) {
    float h = boxSize_;
    float w = boxSize_;
    if (!label_.empty()) {
        w += gap_;
        if (renderer) {
            Rect b = renderer->TextBounds(renderer->AddText(label_, spec_, 1e6f));
            w += b.w;
            h = (std::max)(h, b.h);
        } else {
            w += spec_.size * 3.f;
        }
    }
    return Size{ (std::min)(w, available.w), h };
}

void Checkbox::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    bool hov = HasState(ControlState::Hovered);
    bool prs = HasState(ControlState::Pressed);
    bool on = HasState(ControlState::Checked) || indeterminate_;

    Rect box(rect_.x, rect_.y + (rect_.h - boxSize_) * 0.5f, boxSize_, boxSize_);
    float r = EffectiveRadius(radius_, box.w, box.h);

    Color bg = dis ? boxBgDisabled_
                   : (on ? boxBgChecked_ : (prs ? boxBgPressed_ : (hov ? boxBgHover_ : boxBg_)));
    Color bd = dis ? boxBorderDisabled_ : (on ? boxBgChecked_ : (hov ? boxBorderHover_ : boxBorder_));

    if (bg.a > 0.f) dl.FillRound(box, r, bg);
    dl.StrokeRound(box, r, 1.f, bd);

    if (indeterminate_) {
        float cy = box.y + box.h * 0.5f;
        dl.Line(Point(box.x + box.w * 0.26f, cy), Point(box.x + box.w * 0.74f, cy), 2.f, checkColor_);
    } else if (on) {
        // 勾：两段线，端点按方框比例
        float x1 = box.x + box.w * 0.24f, y1 = box.y + box.h * 0.52f;
        float x2 = box.x + box.w * 0.44f, y2 = box.y + box.h * 0.72f;
        float x3 = box.x + box.w * 0.78f, y3 = box.y + box.h * 0.30f;
        dl.Line(Point(x1, y1), Point(x2, y2), 1.8f, checkColor_);
        dl.Line(Point(x2, y2), Point(x3, y3), 1.8f, checkColor_);
    }

    if (!label_.empty()) {
        uint32_t h = renderer.AddText(label_, spec_, rect_.w);
        Rect b = renderer.TextBounds(h);
        float x = box.R() + gap_;
        dl.Text(h, Rect(x, rect_.y + (rect_.h - b.h) * 0.5f, b.w + 1.f, b.h),
                dis ? labelDisabled_ : labelColor_);
    }

    if (HasState(ControlState::Focused) && FocusVisible()) {
        dl.StrokeRound(Rect(box.x - 2.f, box.y - 2.f, box.w + 4.f, box.h + 4.f), r + 2.f, 2.f,
                       focusRing_);
    }
}

} // namespace xgui
