// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/StackPanel.h"

#include "xgui/Renderer.h"

#include <algorithm>

namespace xgui {

StackPanel::StackPanel() : Control("stackpanel") {
    A11y().role = "group";
}

StackPanel::~StackPanel() {
    auto kids = Children();
    for (Control* c : kids) {
        if (!c) continue;
        RemoveChild(c);
        delete c;
    }
}

Size StackPanel::ChildMeasure(Control* c, const Size& available, Renderer* renderer) {
    if (!c) return Size{};
    if (renderer) {
        const Size s = orient_ == Orientation::Vertical
                           ? c->Measure(Size{ available.w, 1e6f }, renderer)
                           : c->Measure(Size{ 1e6f, available.h }, renderer);
        desired_[c] = s;
        return s;
    }
    // 没有 Renderer（Arrange 阶段）：用上一次 Measure 的结果，别把字量歪
    auto it = desired_.find(c);
    if (it != desired_.end()) return it->second;
    return orient_ == Orientation::Vertical ? c->Measure(Size{ available.w, 1e6f }, nullptr)
                                            : c->Measure(Size{ 1e6f, available.h }, nullptr);
}

Size StackPanel::Measure(const Size& available, Renderer* renderer) {
    float main = 0.f;   // 主轴累计
    float cross = 0.f;  // 交叉轴最大值
    int n = 0;
    for (Control* c : Children()) {
        const Size s = ChildMeasure(c, available, renderer);
        const auto fit = fixedMain_.find(c);
        const bool fixed = fit != fixedMain_.end();
        if (orient_ == Orientation::Vertical) {
            main += fixed ? fit->second : s.h;
            cross = (std::max)(cross, s.w);
        } else {
            main += fixed ? fit->second : s.w;
            cross = (std::max)(cross, s.h);
        }
        ++n;
    }
    if (n > 1) main += gap_ * (float)(n - 1);

    if (orient_ == Orientation::Vertical) {
        contentW_ = (std::max)(0.f, (std::min)(available.w, cross + pad_.H()));
        contentH_ = main + pad_.V();
        // 垂直：宽度撑满可用宽（列表项都是整行），高度按内容
        return Size{ available.w > 0.f ? available.w : contentW_, contentH_ };
    }
    // 水平：宽度按内容，高度也按内容。这里绝不能把 available.h（调用方给的是 1e6）
    // 原样还回去，否则父容器会以为这一行有无限高，整块被撑爆。
    contentW_ = main + pad_.H();
    contentH_ = cross + pad_.V();
    return Size{ contentW_, contentH_ };
}

void StackPanel::Arrange(const Rect& r) {
    rect_ = r;
    const float innerW = (std::max)(0.f, r.w - pad_.H());
    const float innerH = (std::max)(0.f, r.h - pad_.V());
    // 垂直时主轴给无限高重新量：Arrange 到的矩形高度可能比内容小，子控件不能跟着缩
    const Size avail = orient_ == Orientation::Vertical ? Size{ innerW, 1e6f }
                                                       : Size{ 1e6f, innerH };

    float y = r.y + pad_.t;
    float x = r.x + pad_.l;
    for (Control* c : Children()) {
        const Size s = ChildMeasure(c, avail, nullptr);
        const auto fit = fixedMain_.find(c);
        if (orient_ == Orientation::Vertical) {
            const float h = fit != fixedMain_.end() ? fit->second : (std::max)(s.h, 0.f);
            c->Arrange(Rect(x, y, innerW, h));
            y += h + gap_;
        } else {
            const float w = fit != fixedMain_.end() ? fit->second : (std::max)(s.w, 0.f);
            // 交叉轴不再硬撑：行高由最高的子控件决定，矮的（分隔线）自己居中或贴顶
            const float ch = (std::min)((std::max)(s.h, 0.f), innerH);
            const float cy = crossCenter_.count(c) ? y + (innerH - ch) * 0.5f : y;
            c->Arrange(Rect(x, cy, w, ch));
            x += w + gap_;
        }
    }
}

void StackPanel::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    if (rect_.Empty()) return;
    if (card_) {
        dl.FillRound(rect_, radius_, style.ColorOf("surface.overlay", Color::Hex(0xFFFFFFFF)));
        dl.StrokeRound(rect_, radius_, 1.f, style.ColorOf("stroke.subtle", Color::Hex(0xFFE0E0E0)));
    }
    for (Control* c : Children()) {
        if (c->Bounds().Empty()) continue;
        c->Paint(renderer, dl, c->Style());
    }
}

Rect StackPanel::DamageBounds(const Renderer& renderer) const {
    Rect r = rect_;
    for (Control* c : Children()) r = r.Union(c->DamageBounds(renderer));
    return r;
}

bool StackPanel::Tick(float dt) {
    bool moved = false;
    for (Control* c : Children()) {
        if (c->TickAnimation(dt)) moved = true;
        if (c->Tick(dt)) moved = true;
    }
    return moved;
}

namespace {
Control* HitIn(const std::vector<Control*>& kids, const Point& p) {
    Control* hit = nullptr;
    for (Control* c : kids)
        if (c && c->HitBounds().Contains(p)) hit = c;
    return hit;
}
} // namespace

void StackPanel::OnPointerDown(const Point& p) {
    if (Control* c = HitIn(Children(), p)) {
        pressedChild_ = c;
        c->SetStateBit(ControlState::Pressed, true);
        c->OnPointerDown(p);
    }
}

void StackPanel::OnPointerMove(const Point& p) {
    Control* c = HitIn(Children(), p);
    if (c != hoverChild_) {
        if (hoverChild_) {
            hoverChild_->SetStateBit(ControlState::Hovered, false);
            hoverChild_->OnPointerLeave();
        }
        hoverChild_ = c;
        if (c) c->SetStateBit(ControlState::Hovered, true);
    }
    if (c) c->OnPointerMove(p);
}

void StackPanel::OnPointerUp(const Point& p) {
    Control* c = pressedChild_;
    pressedChild_ = nullptr;
    if (!c) return;
    c->SetStateBit(ControlState::Pressed, false);
    c->OnPointerUp(p);
    if (HitIn(Children(), p) == c) c->OnActivate();
}

void StackPanel::OnPointerLeave() {
    if (hoverChild_) {
        hoverChild_->SetStateBit(ControlState::Hovered, false);
        hoverChild_->OnPointerLeave();
        hoverChild_ = nullptr;
    }
    if (pressedChild_) {
        pressedChild_->SetStateBit(ControlState::Pressed, false);
        pressedChild_ = nullptr;
    }
}

bool StackPanel::OnWheel(const Point& p, float delta) {
    if (Control* c = HitIn(Children(), p)) return c->OnWheel(p, delta);
    return false;
}

} // namespace xgui
