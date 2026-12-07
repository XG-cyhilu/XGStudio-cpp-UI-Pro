// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Control.h"

#include "xgui/Renderer.h"

#include <algorithm>
#include <cctype>

namespace xgui {

float ElevationMap::For(uint32_t stateBits) const {
    if (stateBits & (uint32_t)ControlState::Disabled) return disabled;
    if (stateBits & (uint32_t)ControlState::Pressed) return pressed;
    if (stateBits & (uint32_t)ControlState::Hovered) return hovered;
    if (stateBits & (uint32_t)ControlState::Focused) return focused;
    return rest;
}

namespace {
std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}
} // namespace

Control::Control(const char* name) : name_(Lower(name ? name : "")) {
    a11y_.role = name_;
}

void Control::DrawFocusRing(DrawList& dl, float radius, const Color& color) const {
    if (!HasState(ControlState::Focused) || !FocusVisible()) return;
    if (rect_.Empty() || color.a <= 0.f) return;
    // 外扩 2、线宽 2：贴边画会和控件自己的描边糊成一条粗线，
    // Fluent 的焦点环本来就是"框外面再套一圈"。
    dl.StrokeRound(rect_.Inflate(2.f), radius + 2.f, 2.f, color);
}

Control::~Control() {
    // 从父节点的子表里摘掉，避免悬挂指针
    if (parent_) parent_->RemoveChild(this);
    for (Control* c : children_) {
        if (c) c->parent_ = nullptr;
    }
    children_.clear();
}

std::string Control::Prefix() const {
    if (variant_.empty()) return name_;
    return name_ + "." + Lower(variant_);
}

void Control::SetVariant(const char* v) {
    std::string nv = v ? v : "";
    if (nv == variant_) return;
    variant_ = nv;
    InvalidateStyle();
}

void Control::AttachTheme(Theme* theme) {
    if (theme_ == theme) return;
    theme_ = theme;
    InvalidateStyle();
}

void Control::InvalidateStyle() {
    styleVersion_ = 0;
    style_ = StyleSnapshot();
}

const StyleSnapshot& Control::Style() {
    if (!theme_) return style_;
    uint32_t v = theme_->Version();
    if (styleVersion_ == v) return style_;
    style_ = StyleSnapshot(theme_, Prefix(), v);
    styleVersion_ = v;
    OnStyleChanged();   // 只在这里把 token 解析进 POD
    return style_;
}

Control::DirtyHook Control::dirtyHook_;

void Control::SetDirtyHook(DirtyHook fn) { dirtyHook_ = std::move(fn); }

void Control::Invalidate() {
    if (dirtyHook_) dirtyHook_(this);
}

void Control::SetState(uint32_t bits) {
    if (state_ == bits) return;
    state_ = bits;
    a11y_.states = state_;

    // 悬停/按下都走连续量，绘制端 Blend，别在状态切换处硬切颜色。
    // 禁用时两个都归零，否则移出禁用控件还会残留半格 hover 底色。
    // 曲线用 Fluent 2 的 curveDecelerateMid：入口极快、收尾极缓，102/255 之前的
    // 变化肉眼几乎看不出，正好补上"硬切"到"淡入"之间的观感差。
    const bool dis = (state_ & (uint32_t)ControlState::Disabled) != 0;
    const bool hov = !dis && (state_ & (uint32_t)ControlState::Hovered) != 0;
    const bool prs = !dis && (state_ & (uint32_t)ControlState::Pressed) != 0;
    hoverM_.Set(hov ? 1.f : 0.f, hoverMs_ / 1000.f, curves::decelerateMid);
    pressM_.Set(prs ? 1.f : 0.f, pressMs_ / 1000.f, curves::decelerateMid);

    RecomputeTarget();
    Invalidate();
}

void Control::SetStateBit(ControlState s, bool on) {
    uint32_t b = (uint32_t)s;
    SetState(on ? (state_ | b) : (state_ & ~b));
}

void Control::SetElevation(const ElevationMap& m) {
    elev_ = m;
    RecomputeTarget();
}

void Control::SetElevationMotion(float ms) {
    motionMs_ = (std::max)(0.f, ms);
    RecomputeTarget();
}

void Control::RecomputeTarget() {
    float next = elev_.For(state_);
    if (next == target_) return;
    // 从中途改向：起点取当前值，计时清零，视觉上不会跳
    animFrom_ = level_;
    animElapsed_ = 0.f;
    target_ = next;
    if (motionMs_ <= 0.f) level_ = target_;
}

bool Control::TickAnimation(float dt) {
    if (dt <= 0.f) return false;
    bool moved = false;
    if (hoverM_.Tick(dt)) moved = true;
    if (pressM_.Tick(dt)) moved = true;

    if (level_ == target_) return moved;

    float duration = motionMs_ > 0.f ? motionMs_ / 1000.f : 0.f;

    float from = level_;
    if (duration <= 0.f) {
        level_ = target_;
        return from != level_ || moved;
    }

    animElapsed_ += dt;
    float t = Clampf(animElapsed_ / duration, 0.f, 1.f);
    if (t >= 1.f) {
        level_ = target_;
    } else {
        level_ = Lerp(animFrom_, target_, ease_.Eval(t));
    }
    return from != level_ || moved;
}

void Control::SettleAnimation() { level_ = target_; }

Rect Control::DamageBounds(const Renderer& renderer) const {
    (void)renderer;
    return rect_;
}

void Control::AddChild(Control* child) {
    if (!child) return;
    if (child->parent_ == this) return;
    if (child->parent_) child->parent_->RemoveChild(child);
    child->parent_ = this;
    children_.push_back(child);
}

void Control::RemoveChild(Control* child) {
    auto it = std::find(children_.begin(), children_.end(), child);
    if (it == children_.end()) return;
    children_.erase(it);
    if (child) child->parent_ = nullptr;
}

} // namespace xgui
