// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Switch.h"

#include "xgui/Easing.h"

namespace xgui {

Switch::Switch() : Control("switch") {
    SetElevationMotion(0.f);
}

void Switch::SetOn(bool on) {
    SetStateBit(ControlState::Checked, on);
    Retarget();
}

void Switch::Retarget() {
    float target = On() ? 1.f : 0.f;
    if (target == pos_ && !moving_) return;
    posFrom_ = pos_;
    posElapsed_ = 0.f;
    moving_ = true;
}

void Switch::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    SetStateBit(ControlState::Checked, !On());
    Retarget();
    if (onChange_) onChange_(On());
}

bool Switch::Tick(float dt) {
    if (!moving_) return false;
    float target = On() ? 1.f : 0.f;
    float dur = motion_ / 1000.f;
    if (dur <= 0.f) {
        pos_ = target;
        moving_ = false;
        return true;
    }
    posElapsed_ += dt;
    float t = Clampf(posElapsed_ / dur, 0.f, 1.f);
    pos_ = (t >= 1.f) ? target : Lerp(posFrom_, target, curves::decelerateMid.Eval(t));
    if (t >= 1.f) moving_ = false;
    return true;
}

void Switch::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    trackOff_ = s.ColorOf("switch.track", Color::Hex(0xFFF0F0F0));
    trackOffHover_ = s.ColorOf("switch.track.hover", Color::Hex(0xFFE8E8E8));
    trackOffPressed_ = s.ColorOf("switch.track.pressed", Color::Hex(0xFFDCDCDC));
    trackOn_ = s.ColorOf("switch.track.on", Color::Hex(0xFF0F6CBD));
    trackOnHover_ = s.ColorOf("switch.track.on.hover", Color::Hex(0xFF115EA3));
    trackOnPressed_ = s.ColorOf("switch.track.on.pressed", Color::Hex(0xFF0C3B5E));
    trackDisabled_ = s.ColorOf("switch.track.disabled", Color::Hex(0xFFE5E5E5));
    thumbOff_ = s.ColorOf("switch.thumb", Color::Hex(0xFF1B1B1B));
    thumbOn_ = s.ColorOf("switch.thumb.on", Color::Hex(0xFFFFFFFF));
    thumbDisabled_ = s.ColorOf("switch.thumb.disabled", Color::Hex(0xFF9E9E9E));
    borderOff_ = s.ColorOf("switch.border", Color::Hex(0xFF868686));
    borderOn_ = s.ColorOf("switch.border.on", Color::Hex(0xFF0F6CBD));
    trackW_ = s.Number("switch.track.width", trackW_);
    trackH_ = s.Number("switch.track.height", trackH_);
    thumbR_ = s.Number("switch.thumb.radius", thumbR_);
    motion_ = s.Number("switch.motion", motion_);
}

Size Switch::Measure(const Size& available, Renderer*) {
    return Size{ (std::min)(trackW_, available.w), (std::min)(trackH_, available.h) };
}

void Switch::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)renderer;
    (void)style;
    if (rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    bool on = On();

    const float hovT = dis ? 0.f : HoverT();
    const float prsT = dis ? 0.f : PressT();
    const Color track = dis ? trackDisabled_
                            : (on ? Blend(trackOn_, trackOnHover_, trackOnPressed_, hovT, prsT)
                                  : Blend(trackOff_, trackOffHover_, trackOffPressed_, hovT, prsT));
    const Color border = dis ? Color::Hex(0xFFD6D6D6) : (on ? borderOn_ : borderOff_);

    Rect bar(rect_.x, rect_.y + (rect_.h - trackH_) * 0.5f, rect_.w > trackW_ ? trackW_ : rect_.w,
             trackH_);
    dl.FillRound(bar, bar.h * 0.5f, track);
    dl.StrokeRound(bar, bar.h * 0.5f, 1.f, dis ? Color::Hex(0xFFD6D6D6) : (on ? borderOn_ : borderOff_));

    // 滑块：左右留 3 的内边距
    float pad = 3.f;
    float r = (std::min)(thumbR_, bar.h * 0.5f - pad);
    float x0 = bar.x + pad + r;
    float x1 = bar.R() - pad - r;
    float cx = Lerp(x0, x1, pos_);
    dl.Circle(Point(cx, bar.CY()), r, dis ? thumbDisabled_ : (on ? thumbOn_ : thumbOff_));

    if (HasState(ControlState::Focused) && FocusVisible()) {
        float fr = bar.h * 0.5f + 3.f;
        dl.StrokeRound(Rect(bar.CX() - fr - 1.f, bar.CY() - fr, (fr + 1.f) * 2.f, fr * 2.f), fr, 2.f,
                       Color::Hex(0xFF1B1B1B));
    }
}

} // namespace xgui
