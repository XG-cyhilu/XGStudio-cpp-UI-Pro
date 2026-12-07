// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Expander.h"

#include "xgui/Theme.h"

#include "Support.h"

#include <algorithm>
#include <cmath>

namespace xgui {

namespace {
constexpr float kPadX = 16.f;       // 内容左右内边距
constexpr float kPadBottom = 16.f;  // 内容底部内边距
constexpr float kTitleX = 16.f;
constexpr float kChevronRight = 18.f;
constexpr float kAnimTau = 0.055f;  // 高度动画的指数时间常数
} // namespace

Expander::Expander() : Panel("expander") {
    A11y().role = "expander";
    titleSpec_.size = 14.f;
    titleSpec_.weight = 600;
}

void Expander::SetHeader(const std::wstring& t) {
    header_ = t;
    Invalidate();
}

void Expander::SetContent(Control* c) {
    if (content_ == c) return;
    if (content_) RemoveAndDelete(content_);
    content_ = c;
    if (content_) {
        AddChild(content_);
        content_->AttachTheme(GetTheme());
    }
    Invalidate();
}

void Expander::SetIsExpanded(bool on) {
    if (expanded_ == on) return;
    expanded_ = on;
    SetStateBit(ControlState::Expanded, on);
    // 还没上过屏（构建期设初值）：直接给到位，别让页面一开就自己弹一下
    if (!ticked_) progress_ = on ? 1.f : 0.f;
    Invalidate();
}

void Expander::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    const bool dark = GetTheme() && GetTheme()->Dark();
    cardColor_ = s.ColorOf("surface.card", Color::Hex(dark ? 0xFF2B2B2B : 0xFFFFFFFF));
    strokeColor_ = s.ColorOf("stroke.subtle", Color::Hex(dark ? 0xFF3A3A3A : 0xFFE0E0E0));
    hoverColor_ = s.ColorOf("surface.subtle", Color::Hex(dark ? 0xFF323232 : 0xFFF5F5F5));
    textColor_ = s.ColorOf("text.primary", Color::Hex(dark ? 0xFFFFFFFF : 0xFF1B1B1F));
    chevronColor_ = s.ColorOf("text.secondary", Color::Hex(dark ? 0xFFB0B0B0 : 0xFF5C5C5C));
    disabledColor_ = s.ColorOf("text.disabled", detail::DisabledForeground(dark));
    focusRing_ = s.ColorOf("focusRing", textColor_);
    radius_ = s.Number("radius", radius_);
    titleSpec_.size = s.Number("title.size", titleSpec_.size);
}

Size Expander::MeasureCore(const Size& available, Renderer* renderer) {
    const float w = available.w > 0.f ? available.w : 0.f;
    // 没有渲染器（Arrange 阶段的重排）时别重量内容：文字拿不到布局会量出 0，
    // 高度一抖整页跟着跳。沿用上一次的实测高度。
    if (content_ && renderer) {
        const float innerW = (std::max)(0.f, w - kPadX * 2.f);
        const Size s = content_->Measure(Size{ innerW, 1e6f }, renderer);
        contentH_ = (std::max)(0.f, s.h);
    }
    const float extra = contentH_ > 0.f ? (contentH_ + kPadBottom) * progress_ : 0.f;
    return Size{ w, headerH_ + extra };
}

void Expander::ArrangeCore(const Rect& inner) {
    headerRect_ = Rect(inner.x, inner.y, inner.w, headerH_);
    if (content_) {
        content_->Arrange(Rect(inner.x + kPadX, inner.y + headerH_,
                               (std::max)(0.f, inner.w - kPadX * 2.f), contentH_));
    }
}

void Expander::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    dl.FillRound(rect_, radius_, cardColor_);

    const float headH = headerH_;
    const bool dis = Disabled();
    // header 的悬停/按下走基类的连续量：鼠标扫过时是一层浮上来的浅底，不是硬切
    const float hovT = HoverT();
    const float prsT = PressT();
    if (!dis && hovT > 0.01f) {
        Color fill = hoverColor_.WithAlpha(hoverColor_.a * hovT);
        if (prsT > 0.01f) fill = fill.Mix(strokeColor_, 0.35f * prsT);
        // 圆角用同一个半径，视觉上就是"标题行发亮"
        dl.FillRound(Rect(rect_.x, rect_.y, rect_.w, headH), radius_, fill);
    }
    dl.StrokeRound(rect_, radius_, 1.f, strokeColor_);

    // 标题
    const float titleW = (std::max)(0.f, rect_.w - kTitleX - kChevronRight - 24.f);
    if (!header_.empty() && titleW > 0.f && rect_.h > 0.f) {
        const uint32_t h = renderer.AddText(header_, titleSpec_, titleW);
        const Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(rect_.x + kTitleX, rect_.y + (headH - b.h) * 0.5f, titleW, b.h),
                dis ? disabledColor_ : textColor_);
    }

    // chevron：折叠指右（-90°），展开指下（0°）
    {
        const float cx = rect_.R() - kChevronRight;
        const float cy = rect_.y + headH * 0.5f;
        const float ang = -90.f * (1.f - progress_);
        const Color cc = dis ? disabledColor_ : chevronColor_;
        dl.PushRotate(ang, Point(cx, cy));
        dl.Line(Point(cx - 4.5f, cy - 2.4f), Point(cx, cy + 2.2f), 1.4f, cc);
        dl.Line(Point(cx, cy + 2.2f), Point(cx + 4.5f, cy - 2.4f), 1.4f, cc);
        dl.PopTransform();
    }

    // 内容：按当前展开高度裁一刀，展开动画就是"露出更多"
    const float viewH = contentH_ * progress_;
    if (content_ && viewH > 0.5f) {
        const Rect clip(rect_.x, rect_.y + headH, rect_.w, viewH);
        dl.PushClip(clip);
        content_->Paint(renderer, dl, content_->Style());
        dl.PopClip();
    }

    DrawFocusRing(dl, radius_, focusRing_);
}

bool Expander::Tick(float dt) {
    bool moved = Panel::Tick(dt);
    ticked_ = true;

    const float target = expanded_ ? 1.f : 0.f;
    if (std::fabs(progress_ - target) > 0.001f) {
        const float k = 1.f - std::exp(-dt / kAnimTau);
        progress_ += (target - progress_) * k;
        if (std::fabs(progress_ - target) < 0.004f) progress_ = target;
        moved = true;
        // 高度变了，父容器得让位：立刻请它按新尺寸重排一遍
        RequestParentLayout();
    }
    return moved;
}

void Expander::RequestParentLayout() {
    Control* p = Parent();
    auto* panel = dynamic_cast<Panel*>(p);
    if (!panel) return;
    panel->InvalidateChildLayout(this);
    Invalidate();
}

void Expander::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    if (headerRect_.Contains(p)) {
        pressed_ = true;
        SetStateBit(ControlState::Pressed, true);
        Invalidate();
        return;
    }
    if (content_ && progress_ > 0.5f) content_->OnPointerDown(p);
}

void Expander::OnPointerUp(const Point& p) {
    if (Disabled()) {
        pressed_ = false;
        SetStateBit(ControlState::Pressed, false);
        return;
    }
    if (pressed_) {
        pressed_ = false;
        SetStateBit(ControlState::Pressed, false);
        Invalidate();
        if (headerRect_.Contains(p)) {
            Toggle();
            OnActivate();
        }
        return;
    }
    if (content_ && progress_ > 0.5f) content_->OnPointerUp(p);
}

void Expander::OnPointerMove(const Point& p) {
    const bool hov = headerRect_.Contains(p);
    if (hov != hovered_) {
        hovered_ = hov;
        SetStateBit(ControlState::Hovered, hov);
        Invalidate();
    }
    if (content_ && progress_ > 0.5f && !hov) content_->OnPointerMove(p);
}

void Expander::OnPointerLeave() {
    if (hovered_) {
        hovered_ = false;
        SetStateBit(ControlState::Hovered, false);
        Invalidate();
    }
    if (pressed_) {
        pressed_ = false;
        SetStateBit(ControlState::Pressed, false);
    }
    if (content_) content_->OnPointerLeave();
}

} // namespace xgui
