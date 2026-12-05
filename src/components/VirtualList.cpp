// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/VirtualList.h"

#include "xgui/components/ScrollView.h"

#include <algorithm>
#include <cmath>

namespace xgui {

VirtualList::VirtualList() : Control("virtuallist") {
    A11y().role = "list";
}

void VirtualList::SetItemCount(int n) {
    count_ = (std::max)(0, n);
    if (selected_ >= count_) selected_ = count_ - 1;
    hover_ = -1;
    slots_.clear();
    Invalidate();
}

void VirtualList::SetRowHeight(float h) {
    rowH_ = (std::max)(16.f, h);
    slots_.clear();
    Invalidate();
}

void VirtualList::SetSelected(int i) {
    i = (i >= 0 && i < count_) ? i : -1;
    if (i == selected_) return;
    selected_ = i;
    Invalidate();
}

void VirtualList::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    rowHover_ = s.ColorOf("item.hover", Color::Hex(0xFFF5F5F5));
    rowSelected_ = s.ColorOf("item.selected", Color::Hex(0xFFF0F0F0));
    accent_ = s.ColorOf("item.accent", Color::Hex(0xFF0F6CBD));
    textColor_ = s.ColorOf("text.primary", Color::Hex(0xFF1B1B1B));
    subColor_ = s.ColorOf("text.secondary", Color::Hex(0xFF5C5C5C));
    numColor_ = s.ColorOf("text.tertiary", Color::Hex(0xFF808080));
}

Size VirtualList::Measure(const Size& available, Renderer*) {
    return Size{ available.w, ContentHeight() };
}

void VirtualList::Arrange(const Rect& r) {
    rect_ = r;
    // 注意是视口高度，不是 rect_.h —— 内容矩形有 12,000 行那么高
    EnsureSlots((int)std::ceil(Viewport().h / rowH_) + 3);
}

void VirtualList::EnsureSlots(int need) {
    need = (std::max)(need, 4);
    if ((int)slots_.size() < need) slots_.resize(need);
    // 不主动缩容：滚动过程中缩容等于每帧重新分配，换不来什么
}

Rect VirtualList::Viewport() const {
    Rect vis = rect_;
    // 向上找最近的滚动容器：列表可能被 StackPanel 之类的容器包了一层再塞进 ScrollView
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

int VirtualList::IndexAt(const Point& p) const {
    if (count_ <= 0 || rect_.Empty()) return -1;
    const float y = p.y - rect_.y;
    if (y < 0.f) return -1;
    const int i = (int)std::floor(y / rowH_);
    return (i >= 0 && i < count_) ? i : -1;
}

void VirtualList::Paint(Renderer& r, DrawList& dl, const StyleSnapshot& style) {
    if (rect_.Empty() || count_ <= 0) return;

    const Rect vis = Viewport();
    if (vis.Empty()) return;

    int first = (int)std::floor((vis.y - rect_.y) / rowH_);
    int last = (int)std::ceil((vis.B() - rect_.y) / rowH_);
    first = (int)Clampf((float)first, 0.f, (float)(count_ - 1));
    last = (int)Clampf((float)last, 0.f, (float)count_);
    if (last <= first) return;
    lastFirst_ = first;
    lastLast_ = last;

    EnsureSlots(last - first + 2);

    // Renderer 的文本缓存清过一遍的话，槽位里存的全是重号句柄，直接全丢
    if (textEpoch_ != r.TextEpoch()) {
        textEpoch_ = r.TextEpoch();
        for (Slot& s : slots_) s = Slot{};
    }

    TextSpec ts;
    ts.family = style.TextOf("font.family", L"Segoe UI");
    ts.size = 14.f;
    ts.weight = 400;
    ts.ellipsis = true;

    TextSpec ss = ts;
    ss.size = 12.f;

    TextSpec ns = ts;
    ns.size = 12.f;
    ns.align = 2;   // 右对齐

    const float px = rect_.x + 4.f;
    const float pw = rect_.w - 8.f;

    for (int i = first; i < last; ++i) {
        const Rect row(px, rect_.y + i * rowH_, pw, rowH_);
        const bool sel = (i == selected_);
        const bool hot = (i == hover_);

        if (sel || hot) dl.FillRound(row, 4.f, sel ? rowSelected_ : rowHover_);
        if (sel) {
            // Fluent 的选中标志：左侧一条 3px 强调色
            dl.FillRound(Rect(row.x + 1.f, row.y + 8.f, 3.f, row.h - 16.f), 1.5f, accent_);
        }

        Slot& s = SlotFor(i, r, ts, ss, ns);

        const float tx = row.x + 14.f;
        const float tw = row.w - 28.f;

        if (!s.sub) {
            const Rect tb(tx, row.y + (row.h - 20.f) * 0.5f, tw, 20.f);
            dl.Text(s.title, tb, textColor_);
        } else {
            dl.Text(s.title, Rect(tx, row.y + 8.f, tw, 20.f), textColor_);
            dl.Text(s.sub, Rect(tx, row.y + 29.f, tw - 60.f, 16.f), subColor_);
        }
        if (number_) dl.Text(s.num, Rect(row.R() - 62.f, row.y + 8.f, 46.f, 20.f), numColor_);
    }
}

VirtualList::Slot& VirtualList::SlotFor(int index, Renderer& r,
                                        const TextSpec& ts, const TextSpec& ss, const TextSpec& ns) {
    for (Slot& s : slots_) if (s.index == index) return s;

    Slot* free = nullptr;
    for (Slot& s : slots_) if (s.index < 0) { free = &s; break; }
    // 槽位全满：回收离当前行最远的那个。可见区的行数量已经预留过，不会互相踩。
    if (!free) {
        size_t victim = 0;
        int victimDist = -1;
        for (size_t i = 0; i < slots_.size(); ++i) {
            const int d = std::abs(slots_[i].index - index);
            if (d > victimDist) { victimDist = d; victim = i; }
        }
        free = &slots_[victim];
    }

    free->index = index;
    free->title = r.AddText(title_ ? title_(index) : std::wstring(), ts, rect_.w - 100.f);
    free->sub = subtitle_ ? r.AddText(subtitle_(index), ss, rect_.w - 120.f) : 0;
    free->num = number_ ? r.AddText(number_(index), ns, 60.f) : 0;
    return *free;
}

void VirtualList::OnPointerDown(const Point& p) {
    const int i = IndexAt(p);
    SetSelected(i);
}

void VirtualList::OnPointerMove(const Point& p) {
    const int i = IndexAt(p);
    if (i != hover_) {
        hover_ = i;
        Invalidate();
    }
}

void VirtualList::OnPointerLeave() {
    if (hover_ >= 0) {
        hover_ = -1;
        Invalidate();
    }
}

} // namespace xgui
