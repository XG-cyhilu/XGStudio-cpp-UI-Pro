// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/VirtualStack.h"

#include "xgui/Renderer.h"
#include "xgui/components/ScrollView.h"

#include <algorithm>
#include <cmath>

namespace xgui {

namespace {
// 主题要递归挂：item 往往是"容器 + 一串子控件"整棵树刚 new 出来的，
// 只给根节点 AttachTheme 的话，里面的按钮/复选框全是默认黑块。
void AttachDeep(Control* c, Theme* t) {
    if (!c) return;
    c->AttachTheme(t);
    for (Control* k : c->Children()) AttachDeep(k, t);
}
} // namespace

VirtualStack::VirtualStack() : Control("virtualstack") {
    A11y().role = "list";
}

void VirtualStack::SetItemCount(int n) {
    count_ = (std::max)(0, n);
    InvalidateHeights();
    // 现有实例全部作废（项数变了，index 语义也变了）
    for (Instance& in : instances_) {
        if (in.c) RemoveChild(in.c);
        in.index = -1;
    }
    live_.clear();
    pool_.clear();
    for (size_t i = 0; i < instances_.size(); ++i) pool_.push_back(i);
}

void VirtualStack::InvalidateHeights() {
    heights_.assign((size_t)count_, -1.f);
    RebuildPrefix();
}

void VirtualStack::RebuildPrefix() {
    prefix_.assign((size_t)count_ + 1, 0.f);
    const float w = lastW_ > 0.f ? lastW_ : 400.f;
    for (int i = 0; i < count_; ++i) {
        prefix_[i + 1] = prefix_[i] + HeightFor(i, w) + gap_;
    }
    contentH_ = prefix_[count_];

    // 内容高变了要立刻告诉滚动容器，否则滚动条与 maxOffset 还按旧值算
    for (Control* p = Parent(); p; p = p->Parent()) {
        if (auto* sv = dynamic_cast<ScrollView*>(p)) {
            sv->SetContentHeight(contentH_);
            break;
        }
    }
}

float VirtualStack::HeightFor(int index, float w) {
    if (index < 0 || index >= (int)heights_.size()) return estimate_;
    if (heights_[(size_t)index] > 0.f) return heights_[(size_t)index];
    float h = estimate_;
    if (heightOf_) {
        const float v = heightOf_(index, w);
        if (v > 0.f) h = v;
    }
    return h;
}

float VirtualStack::ContentHeight() const {
    return prefix_.empty() ? 0.f : prefix_[(size_t)count_];
}

float VirtualStack::OffsetOf(int index) const {
    if (prefix_.empty()) return 0.f;
    index = (int)std::max(0, (std::min)(index, count_));
    return prefix_[(size_t)index];
}

int VirtualStack::IndexAtY(float y) const {
    if (count_ <= 0 || prefix_.empty()) return 0;
    int lo = 0, hi = count_;
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (prefix_[(size_t)mid] <= y) lo = mid; else hi = mid - 1;
    }
    return (std::min)(lo, count_ - 1);
}

Rect VirtualStack::Viewport() const {
    Rect vis = rect_;
    for (const Control* p = Parent(); p; p = p->Parent()) {
        const auto* sv = dynamic_cast<const ScrollView*>(p);
        if (!sv) continue;
        const Rect inContent = sv->ViewportInContent();
        const float top = (std::max)(rect_.y, inContent.y);
        const float bottom = (std::min)(rect_.B(), inContent.B());
        vis = Rect(rect_.x, top, rect_.w, (std::max)(0.f, bottom - top));
        break;
    }
    return vis;
}

Size VirtualStack::Measure(const Size& available, Renderer*) {
    if (std::fabs(available.w - lastW_) > 0.5f) {
        lastW_ = available.w;
        // 宽度变了，所有实测高度都不作数（换行行数会变）
        heights_.assign((size_t)count_, -1.f);
        RebuildPrefix();
    }
    return Size{ available.w, ContentHeight() };
}

void VirtualStack::Arrange(const Rect& r) {
    rect_ = r;
    if (std::fabs(r.w - lastW_) > 0.5f && lastW_ > 0.f) {
        lastW_ = r.w;
        heights_.assign((size_t)count_, -1.f);
        RebuildPrefix();
    }
    // 没有 Renderer，只能按缓存高度重排已有实例
    LayoutWindow(nullptr, false);
}

Control* VirtualStack::TakeFromPool(int kind) {
    for (size_t i = 0; i < pool_.size(); ++i) {
        const size_t slot = pool_[i];
        if (instances_[slot].kind != kind) continue;
        pool_.erase(pool_.begin() + (long)i);
        return instances_[slot].c;
    }
    return nullptr;
}

void VirtualStack::ReturnToPool(size_t slot) {
    Instance& in = instances_[slot];
    if (!in.c) return;
    if (releaser_ && in.index >= 0) releaser_(in.index, in.c);
    if (in.c->Parent() == this) RemoveChild(in.c);
    in.c->SetStateBit(ControlState::Hovered, false);
    in.c->SetStateBit(ControlState::Pressed, false);
    in.index = -1;
    pool_.push_back(slot);
}

Control* VirtualStack::EnsureItem(int index, float w, Renderer* renderer) {
    auto it = live_.find(index);
    if (it != live_.end()) return instances_[it->second].c;

    const int kind = kindOf_ ? kindOf_(index) : 0;
    Control* c = TakeFromPool(kind);
    size_t slot = 0;
    if (c) {
        // 从池里捞到一个旧实例：重新绑定数据
        for (size_t i = 0; i < instances_.size(); ++i) {
            if (instances_[i].c == c) { slot = i; break; }
        }
        instances_[slot].index = index;
    } else {
        c = creator_ ? creator_(index) : nullptr;
        if (!c) return nullptr;
        owned_.emplace_back(c);
        instances_.push_back(Instance{ c, kind, index });
        slot = instances_.size() - 1;
    }

    if (binder_) binder_(index, c);
    if (!c->GetTheme()) AttachDeep(c, GetTheme());
    if (c->Parent() != this) AddChild(c);
    live_[index] = slot;
    (void)w;
    (void)renderer;
    return c;
}

void VirtualStack::LayoutWindow(Renderer* renderer, bool) {
    if (count_ <= 0 || rect_.Empty()) return;
    const Rect vis = Viewport();
    if (vis.Empty()) return;

    const float top = vis.y - rect_.y;
    const float bottom = vis.B() - rect_.y;

    int first = IndexAtY(top);
    int last = IndexAtY(bottom) + 1;
    first = (int)std::max(0, (std::min)(first, count_ - 1));
    last = (int)std::max(first + 1, (std::min)(last, count_));
    lastFirst_ = first;
    lastLast_ = last;

    // 先回收出界的
    for (auto it = live_.begin(); it != live_.end();) {
        if (it->first < first || it->first >= last) {
            ReturnToPool(it->second);
            it = live_.erase(it);
        } else {
            ++it;
        }
    }

    float y = rect_.y + OffsetOf(first);
    bool heightsChanged = false;
    for (int i = first; i < last; ++i) {
        Control* c = EnsureItem(i, rect_.w, renderer);
        if (!c) break;
        // 只在"没实测过"的时候量。量一次就记下来，后面每帧直接按记住的高度摆；
        // 每帧把 8 个块连同里面的按钮文字重新量一遍，正是滚起来发涩的来源。
        if (renderer && heights_[(size_t)i] <= 0.f) {
            const Size want = c->Measure(Size{ rect_.w, 1e6f }, renderer);
            if (want.h > 0.f) {
                heights_[(size_t)i] = want.h;
                heightsChanged = true;
            }
        }
        const float h = heights_[(size_t)i] > 0.f ? heights_[(size_t)i] : HeightFor(i, rect_.w);
        c->Arrange(Rect(rect_.x + 1.f, y, (std::max)(0.f, rect_.w - 2.f), h));
        y += h + gap_;
    }

    if (heightsChanged) RebuildPrefix();
}

void VirtualStack::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty() || count_ <= 0) return;
    LayoutWindow(&renderer, false);
    for (auto& kv : live_) {
        Control* c = instances_[kv.second].c;
        if (c && !c->Bounds().Empty()) c->Paint(renderer, dl, c->Style());
    }
}

Rect VirtualStack::DamageBounds(const Renderer& renderer) const {
    Rect r = rect_;
    for (const auto& kv : live_) {
        Control* c = instances_[kv.second].c;
        if (c) r = r.Union(c->DamageBounds(renderer));
    }
    return r;
}

Control* VirtualStack::HitChild(const Point& p) const {
    Control* hit = nullptr;
    for (const auto& kv : live_) {
        Control* c = instances_[kv.second].c;
        if (c && c->HitBounds().Contains(p)) hit = c;   // 后画的在上
    }
    return hit;
}

void VirtualStack::OnPointerDown(const Point& p) {
    if (Control* c = HitChild(p)) {
        pressedChild_ = c;
        c->SetStateBit(ControlState::Pressed, true);
        c->OnPointerDown(p);
    }
}

void VirtualStack::OnPointerMove(const Point& p) {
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

void VirtualStack::OnPointerUp(const Point& p) {
    Control* c = pressedChild_;
    pressedChild_ = nullptr;
    if (!c) return;
    c->SetStateBit(ControlState::Pressed, false);
    c->OnPointerUp(p);
    if (HitChild(p) == c) c->OnActivate();
}

void VirtualStack::OnPointerLeave() {
    if (hoverChild_) {
        hoverChild_->SetStateBit(ControlState::Hovered, false);
        hoverChild_->OnPointerLeave();
        hoverChild_ = nullptr;
    }
    if (pressedChild_) {
        pressedChild_->SetStateBit(ControlState::Pressed, false);
        pressedChild_ = nullptr;
    }
    for (const auto& kv : live_) {
        Control* it = instances_[kv.second].c;
        if (it) it->OnPointerLeave();
    }
}

bool VirtualStack::Tick(float dt) {
    bool moved = false;
    for (const auto& kv : live_) {
        Control* c = instances_[kv.second].c;
        if (!c) continue;
        if (c->TickAnimation(dt)) moved = true;
        if (c->Tick(dt)) moved = true;
    }
    return moved;
}

bool VirtualStack::OnWheel(const Point& p, float delta) {    // item 里可能嵌着能滚的东西（比如一个子列表），先让它吃
    if (Control* c = HitChild(p)) return c->OnWheel(p, delta);
    return false;
}

void VirtualStack::ScrollToIndex(int index) {
    index = (int)std::max(0, (std::min)(index, count_ - 1));
    const float y = rect_.y + OffsetOf(index) - 8.f;
    for (Control* p = Parent(); p; p = p->Parent()) {
        if (auto* sv = dynamic_cast<ScrollView*>(p)) {
            sv->ScrollToSmooth(y - sv->Bounds().y);
            return;
        }
    }
}

} // namespace xgui
