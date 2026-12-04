// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Slider.h"

namespace xgui {

Slider::Slider() : Control("slider") { thumbPos_.Jump(value_); }

void Slider::SetValue(float v01) {
    value_ = Clampf(v01, 0.f, 1.f);
}

bool Slider::Tick(float dt) {
    // 真的开始拖了就把弹簧钉在手上，任何滞后都会被当成"不跟手"
    if (followPointer_) {
        thumbPos_.Jump(value_);
        return false;
    }
    thumbPos_.SetTarget(value_);
    return thumbPos_.Tick(dt);
}

void Slider::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    track_ = s.ColorOf("slider.track", Color::Hex(0xFFE0E0E0));
    trackHover_ = s.ColorOf("slider.track.hover", Color::Hex(0xFFD6D6D6));
    fill_ = s.ColorOf("slider.fill", Color::Hex(0xFF0F6CBD));
    fillHover_ = s.ColorOf("slider.fill.hover", Color::Hex(0xFF115EA3));
    fillDisabled_ = s.ColorOf("slider.fill.disabled", Color::Hex(0xFFBDBDBD));
    thumb_ = s.ColorOf("slider.thumb", Color::Hex(0xFFFFFFFF));
    thumbHover_ = s.ColorOf("slider.thumb.hover", Color::Hex(0xFFF5F5F5));
    thumbBorder_ = s.ColorOf("slider.thumb.border", Color::Hex(0xFF868686));
    trackH_ = s.Number("slider.track.height", trackH_);
    thumbR_ = s.Number("slider.thumb.radius", thumbR_);
    minWidth_ = s.Number("slider.minWidth", minWidth_);
}

Size Slider::Measure(const Size& available, Renderer*) {
    float h = (std::max)(thumbR_ * 2.f, trackH_);
    return Size{ (std::min)((std::max)(minWidth_, 0.f), available.w), (std::min)(h, available.h) };
}

Rect Slider::TrackRect() const {
    // 拇指半径内缩，轨道两端不越过拇指中心
    float x = rect_.x + thumbR_;
    float w = rect_.w - thumbR_ * 2.f;
    if (w < 0.f) w = 0.f;
    return Rect(x, rect_.CY() - trackH_ * 0.5f, w, trackH_);
}

void Slider::SetFromX(float x) {
    Rect t = TrackRect();
    float v = t.w > 0.f ? (x - t.x) / t.w : 0.f;
    v = Clampf(v, 0.f, 1.f);
    if (v == value_) return;
    value_ = v;
    // 拖动过程中必须自己报脏：否则只有松手那一刻被别的事件带着重画，
    // 表现就是"拖的时候不动，一松手才跳过去"。
    Invalidate();
    if (onChange_) onChange_(ScaledValue());
}

void Slider::OnPointerDown(const Point& p) {
    followPointer_ = false;   // 先让弹簧把拇指弹过去
    SetStateBit(ControlState::Dragging, true);
    SetFromX(p.x);
}

void Slider::OnPointerMove(const Point& p) {
    if (!HasState(ControlState::Dragging)) return;
    followPointer_ = true;    // 开始拖了，立刻锁死跟随
    SetFromX(p.x);
}

void Slider::OnPointerUp(const Point& p) {
    // 指针抬起时可能已经越界，补最后一跳，保证松手位置就是落点
    if (HasState(ControlState::Dragging)) SetFromX(p.x);
    SetStateBit(ControlState::Dragging, false);
    followPointer_ = false;
}

void Slider::OnKeyDown(int vk) {
    if (HasState(ControlState::Disabled)) return;
    float step = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.1f : 0.01f;
    float before = value_;
    if (vk == VK_LEFT) SetValue(value_ - step);
    else if (vk == VK_RIGHT) SetValue(value_ + step);
    else return;
    if (value_ != before && onChange_) onChange_(ScaledValue());
}

void Slider::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)renderer;
    (void)style;
    if (rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    bool drag = HasState(ControlState::Dragging);
    // 拖动时保持满悬停态，松手再淡出
    const float hovT = dis ? 0.f : (drag ? 1.f : HoverT());

    Rect t = TrackRect();
    Color tc = track_.Mix(trackHover_, hovT);
    Color fc = dis ? fillDisabled_ : fill_.Mix(fillHover_, hovT);
    float r = t.h * 0.5f;

    dl.FillRound(t, r, tc);
    // 填充与拇指都跟弹簧位置走：点击轨道/按方向键时是滑过去，不是瞬移
    const float tv = thumbPos_.Value();
    float fillW = t.w * tv;
    if (fillW > 0.f) dl.FillRound(Rect(t.x, t.y, fillW, t.h), r, fc);

    float cx = t.x + t.w * tv;
    float rad = thumbR_ - 1.f;
    dl.Circle(Point(cx, t.CY()), rad + 1.f, dis ? Color::Hex(0xFFD6D6D6) : thumbBorder_);
    dl.Circle(Point(cx, t.CY()), rad, dis ? Color::Hex(0xFFF0F0F0) : thumb_.Mix(thumbHover_, hovT));

    if (HasState(ControlState::Focused) && FocusVisible()) {
        float fr = thumbR_ + 3.f;
        dl.StrokeRound(Rect(cx - fr, t.CY() - fr, fr * 2.f, fr * 2.f), fr, 2.f,
                       Color::Hex(0xFF1B1B1B));
    }
}

} // namespace xgui
