// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Panel.h"

#include "xgui/Renderer.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace xgui {

Panel::Panel(const char* name) : Control(name) {
    A11y().role = "group";
}

Panel::~Panel() {
    // 拷贝一份再删：RemoveChild 会改 children_
    auto kids = Children();
    for (Control* c : kids) {
        if (!c) continue;
        Control::RemoveChild(c);
        delete c;
    }
}

void Panel::AttachDeep(Control* c) {
    if (!c) return;
    if (GetTheme()) c->AttachTheme(GetTheme());
    for (Control* k : c->Children()) AttachDeep(k);
}

void Panel::AddChild(Control* c) {
    if (!c) return;
    Control::AddChild(c);
    // 父已经有主题就整棵灌下去；父还没挂的话，等 OnStyleChanged 再补
    AttachDeep(c);
    Invalidate();
}

void Panel::AttachTheme(Theme* theme) {
    Control::AttachTheme(theme);
    for (Control* c : Children()) AttachDeep(c);
}

void Panel::OnStyleChanged() {
    // 兜底：容器的主题是后挂的（先组装、后 AttachTheme），那会儿加进来的
    // 子控件还是空主题。样式重建的这一刻把整棵树补齐，只补没挂的。
    for (Control* c : Children()) {
        if (c && !c->GetTheme()) AttachDeep(c);
    }
}

void Panel::DetachChild(Control* c) {
    if (!c) return;
    Control::RemoveChild(c);
    desired_.erase(c);
    if (hoverChild_ == c) hoverChild_ = nullptr;
    if (pressedChild_ == c) pressedChild_ = nullptr;
    Invalidate();
}

void Panel::RemoveAndDelete(Control* c) {
    if (!c) return;
    DetachChild(c);
    delete c;
}

void Panel::ClearChildren() {
    auto kids = Children();
    for (Control* c : kids) RemoveAndDelete(c);
}

Rect Panel::InnerRect() const {
    return Rect(rect_.x + pad_.l, rect_.y + pad_.t,
                (std::max)(0.f, rect_.w - pad_.H()), (std::max)(0.f, rect_.h - pad_.V()));
}

Size Panel::ChildMeasure(Control* c, const Size& available, Renderer* renderer) {
    if (!c) return Size{};
    if (renderer) {
        const Size s = c->Measure(available, renderer);
        desired_[c] = s;
        return s;
    }
    auto it = desired_.find(c);
    if (it != desired_.end()) return it->second;
    // 没量过又没有渲染器：只能给个保守值，至少不会因为 1e6 把父容器撑爆
    return c->Measure(available, nullptr);
}

Size Panel::DesiredOf(Control* c) const {
    auto it = desired_.find(c);
    return it != desired_.end() ? it->second : Size{};
}

Size Panel::Measure(const Size& available, Renderer* renderer) {
    const Size inner{ (std::max)(0.f, available.w - pad_.H()),
                      (std::max)(0.f, available.h - pad_.V()) };
    Size content = MeasureCore(inner, renderer);
    return Size{ content.w + pad_.H(), content.h + pad_.V() };
}

void Panel::Arrange(const Rect& r) {
    rect_ = r;
    ArrangeCore(InnerRect());
}

void Panel::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    if (rect_.Empty()) return;
    if (card_) {
        dl.FillRound(rect_, cardR_, style.ColorOf("surface.overlay", Color::Hex(0xFFFFFFFF)));
        dl.StrokeRound(rect_, cardR_, 1.f, style.ColorOf("stroke.subtle", Color::Hex(0xFFE0E0E0)));
    }
    PaintCore(renderer, dl, style);
    for (Control* c : Children()) {
        if (!c || c->Bounds().Empty()) continue;
        c->Paint(renderer, dl, c->Style());
    }
}

Rect Panel::DamageBounds(const Renderer& renderer) const {
    Rect r = rect_;
    for (Control* c : Children()) {
        if (!c) continue;
        r = r.Union(c->DamageBounds(renderer));
    }
    return r;
}

bool Panel::Tick(float dt) {
    // 子控件的动画得有人推：复选框打勾、嵌套滚动容器追平滑位置。
    // 这里连 TickAnimation 一起推，宿主只推外层容器就够。
    bool moved = false;
    for (Control* c : Children()) {
        if (!c) continue;
        if (c->TickAnimation(dt)) moved = true;
        if (c->Tick(dt)) moved = true;
    }
    return moved;
}

void Panel::InvalidateChildLayout(Control* c) {
    if (c) desired_.erase(c);
    const Rect r = rect_;
    if (r.Empty()) return;
    // 只给宽度、高度放开：让这一层按新尺寸重新量，自己的高度也可能跟着变
    const Size s = Measure(Size{ r.w, 1e6f }, nullptr);
    const float h = (std::max)(r.h, s.h);
    Arrange(Rect(r.x, r.y, r.w, h));
    // 自己长高了，上一层也得知道
    if (Control* p = Parent()) {
        if (auto* panel = dynamic_cast<Panel*>(p)) panel->InvalidateChildLayout(this);
    }
}

Control* Panel::HitChild(const Point& p) const {
    // 后加的压在上面，和绘制顺序一致：从后往前找第一个命中的
    const auto& kids = Children();
    for (size_t i = kids.size(); i-- > 0;) {
        Control* c = kids[i];
        if (!c) continue;
        if (!c->HitBounds().Contains(p)) continue;
        // 命中的是容器就继续往里钻，否则外层容器会把内层按钮的点击吃掉
        if (auto* inner = dynamic_cast<Panel*>(c)) {
            if (Control* deep = inner->HitChild(p)) return deep;
        }
        return c;
    }
    return nullptr;
}

void Panel::OnPointerDown(const Point& p) {
    Control* c = HitChild(p);
    if (!c) return;
    pressedChild_ = c;
    c->SetStateBit(ControlState::Pressed, true);
    c->OnPointerDown(p);
}

void Panel::OnPointerMove(const Point& p) {
    Control* c = HitChild(p);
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

void Panel::OnPointerUp(const Point& p) {
    Control* c = pressedChild_;
    pressedChild_ = nullptr;
    if (!c) return;
    c->SetStateBit(ControlState::Pressed, false);
    c->OnPointerUp(p);
    // 松手时还在它身上才算激活（拖出去再松不该触发）
    if (c->HitBounds().Contains(p)) c->OnActivate();
}

void Panel::OnPointerLeave() {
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

bool Panel::OnWheel(const Point& p, float delta) {
    if (Control* c = HitChild(p)) return c->OnWheel(p, delta);
    return false;
}

} // namespace xgui
