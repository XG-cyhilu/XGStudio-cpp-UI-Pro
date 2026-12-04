// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Radio.h"

namespace xgui {

Radio::Radio() : Control("radio") {
    SetElevationMotion(90.f);
}

void Radio::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (Checked()) return;      // 已选中再点不取消
    SetStateBit(ControlState::Checked, true);
    if (onSelect_) onSelect_();
}

void Radio::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("radio.bg", Color::Hex(0xFFFFFFFF));
    bgHover_ = s.ColorOf("radio.bg.hover", Color::Hex(0xFFF5F5F5));
    bgPressed_ = s.ColorOf("radio.bg.pressed", Color::Hex(0xFFEBEBEB));
    bgDisabled_ = s.ColorOf("radio.bg.disabled", Color::Hex(0xFFF0F0F0));
    border_ = s.ColorOf("radio.border", Color::Hex(0xFF868686));
    borderHover_ = s.ColorOf("radio.border.hover", Color::Hex(0xFF5C5C5C));
    borderDisabled_ = s.ColorOf("radio.border.disabled", Color::Hex(0xFFD6D6D6));
    dot_ = s.ColorOf("radio.dot", Color::Hex(0xFF0F6CBD));
    labelColor_ = s.ColorOf("radio.fg", Color::Hex(0xFF1B1B1B));
    labelDisabled_ = s.ColorOf("radio.fg.disabled", Color::Hex(0xFFBDBDBD));
    focusRing_ = s.ColorOf("radio.focusRing", Color::Hex(0xFF1B1B1B));
    size_ = s.Number("radio.size", size_);
    dotRatio_ = s.Number("radio.dot.ratio", dotRatio_);
    gap_ = s.Number("radio.gap", gap_);
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    spec_.size = s.Number("radio.font.size", 14.0);
    spec_.lineHeight = s.Number("radio.font.line", 20.0);
}

Size Radio::Measure(const Size& available, Renderer* renderer) {
    float h = size_;
    float w = size_;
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

bool Radio::Tick(float dt) {
    const float want = HasState(ControlState::Checked) ? 1.f : 0.f;
    if (dotM_.Target() != want) dotM_.Set(want, 0.14f, curves::decelerateMin);
    return dotM_.Tick(dt);
}

void Radio::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    float dotT = dotM_.Value();

    Point c(rect_.x + size_ * 0.5f, rect_.y + rect_.h * 0.5f);
    float rad = size_ * 0.5f;
    Rect box(c.x - rad, c.y - rad, size_, size_);

    float hovT = dis ? 0.f : HoverT();
    float prsT = dis ? 0.f : PressT();
    Color bg = dis ? bgDisabled_ : Blend(bg_, bgHover_, bgPressed_, hovT, prsT);
    Color bd = dis ? borderDisabled_ : Blend(border_, borderHover_, borderHover_, hovT, prsT);
    if (!dis) bd = bd.Mix(dot_, dotT);

    // 没有圆形描边命令，用两个同心圆留出 1px 环
    dl.Circle(c, rad, bd);
    dl.Circle(c, rad - 1.f, bg);

    if (dotT > 0.01f) dl.Circle(c, rad * dotRatio_ * dotT, dis ? borderDisabled_ : dot_);

    if (HasState(ControlState::Focused) && FocusVisible()) {
        float fr = rad + 3.f;
        dl.StrokeRound(Rect(c.x - fr, c.y - fr, fr * 2.f, fr * 2.f), fr, 2.f, focusRing_);
    }

    if (!label_.empty()) {
        uint32_t h = renderer.AddText(label_, spec_, rect_.w);
        Rect b = renderer.TextBounds(h);
        float x = box.R() + gap_;
        dl.Text(h, Rect(x, rect_.y + (rect_.h - b.h) * 0.5f, b.w + 1.f, b.h),
                dis ? labelDisabled_ : labelColor_);
    }
}

} // namespace xgui
