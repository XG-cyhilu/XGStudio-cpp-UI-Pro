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
    checkM_.Set(on ? 1.f : 0.f, 0.16f, curves::decelerateMin);
}

bool Checkbox::Tick(float dt) { return checkM_.Tick(dt); }

void Checkbox::Toggle() {
    if (indeterminate_) {
        indeterminate_ = false;
        SetStateBit(ControlState::Checked, true);
        checkM_.Set(1.f, 0.16f, curves::decelerateMin);
    } else {
        const bool next = !HasState(ControlState::Checked);
        SetStateBit(ControlState::Checked, next);
        checkM_.Set(next ? 1.f : 0.f, 0.16f, curves::decelerateMin);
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
    bool on = HasState(ControlState::Checked) || indeterminate_;
    float ckT = indeterminate_ ? 1.f : checkM_.Value();

    Rect box(rect_.x, rect_.y + (rect_.h - boxSize_) * 0.5f, boxSize_, boxSize_);
    float r = EffectiveRadius(radius_, box.w, box.h);

    // 底色先按悬停/按下混，再按勾选进度染成实心色
    float hovT = dis ? 0.f : HoverT();
    float prsT = dis ? 0.f : PressT();
    Color bg = dis ? boxBgDisabled_ : Blend(boxBg_, boxBgHover_, boxBgPressed_, hovT, prsT);
    Color bd = dis ? boxBorderDisabled_ : Blend(boxBorder_, boxBorderHover_, boxBorderHover_, hovT, prsT);
    if (!dis && ckT > 0.f) {
        bg = bg.Mix(boxBgChecked_, ckT);
        bd = bd.Mix(boxBgChecked_, ckT);
    }

    if (bg.a > 0.f) dl.FillRound(box, r, bg);
    dl.StrokeRound(box, r, 1.f, bd);

    // 勾/横杠按勾选进度淡入淡出，不用缩短线段——反选时缩短看着像卡带
    const Color mark = checkColor_.WithAlpha(checkColor_.a * (dis ? 0.45f : ckT));
    if (indeterminate_) {
        float cy = box.y + box.h * 0.5f;
        dl.Line(Point(box.x + box.w * 0.26f, cy), Point(box.x + box.w * 0.74f, cy), 2.f, mark);
    } else if (ckT > 0.01f) {
        float x1 = box.x + box.w * 0.24f, y1 = box.y + box.h * 0.52f;
        float x2 = box.x + box.w * 0.44f, y2 = box.y + box.h * 0.72f;
        float x3 = box.x + box.w * 0.78f, y3 = box.y + box.h * 0.30f;
        dl.Line(Point(x1, y1), Point(x2, y2), 1.8f, mark);
        dl.Line(Point(x2, y2), Point(x3, y3), 1.8f, mark);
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
