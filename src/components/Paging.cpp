// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Paging.h"

#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {
namespace {
const std::wstring kEmpty;
} // namespace

// ============================ PagerControl ============================

PagerControl::PagerControl() : Control("pager") {
    spec_.size = 12.f;
    spec_.weight = 400;
    spec_.align = 1;
    A11y().role = "pager";
}

void PagerControl::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    fg_ = s.ColorOf("pager.fg", Color::Hex(0xFF1B1B1B));
    fgCurrent_ = s.ColorOf("pager.fg.current", Color::Hex(0xFFFFFFFF));
    bgCurrent_ = s.ColorOf("pager.bg.current", Color::Hex(0xFF0F6CBD));
    hoverBg_ = s.ColorOf("pager.bg.hover", Color::Hex(0x0F000000));
    pressBg_ = s.ColorOf("pager.bg.press", Color::Hex(0x14000000));
    ellipsisFg_ = s.ColorOf("pager.fg.ellipsis", Color::Hex(0xFF808080));
    disabledFg_ = s.ColorOf("pager.fg.disabled", Color::Hex(0xFFBDBDBD));
    btn_ = s.Number("pager.button.size", btn_);
    gap_ = s.Number("pager.gap", gap_);
    radius_ = s.Number("pager.radius", radius_);
    spec_.size = s.Number("pager.font.size", spec_.size);
}

void PagerControl::SetPageCount(int n) {
    count_ = (std::max)(0, n);
    if (page_ >= count_) page_ = (std::max)(0, count_ - 1);
    BuildSlots();
    LayoutSlots();
    Invalidate();
}

void PagerControl::SetPage(int i) {
    if (count_ <= 0) return;
    i = (int)Clampf((float)i, 0.f, (float)(count_ - 1));
    if (i == page_) return;
    page_ = i;
    BuildSlots();
    LayoutSlots();
    Invalidate();
}

const std::wstring& PagerControl::SlotText(int i) const {
    if (i < 0 || i >= (int)slots_.size()) return kEmpty;
    return slots_[(size_t)i].text;
}

// 折叠规则照 WinUI：总页数 <= 7 全列；否则常驻首页、末页、当前页左右各一页，
// 中间断开的地方放一个 "…"。断开只剩一页时直接显示那一页，不用省略号。
void PagerControl::BuildSlots() {
    slots_.clear();
    if (count_ <= 0) return;

    auto addPage = [&](int p) {
        Slot s;
        s.page = p;
        s.text = std::to_wstring(p + 1);
        slots_.push_back(s);
    };
    auto addEllipsis = [&]() {
        Slot s;
        s.ellipsis = true;
        s.text = L"\u2026";
        slots_.push_back(s);
    };

    if (count_ <= 7) {
        for (int i = 0; i < count_; ++i) addPage(i);
        return;
    }

    addPage(0);
    const int lo = (std::max)(1, page_ - 1);
    const int hi = (std::min)(count_ - 2, page_ + 1);
    if (lo > 1) {
        if (lo == 2) addPage(1);
        else addEllipsis();
    }
    for (int i = lo; i <= hi; ++i) addPage(i);
    if (hi < count_ - 2) {
        if (hi == count_ - 3) addPage(count_ - 2);
        else addEllipsis();
    }
    addPage(count_ - 1);
}

Size PagerControl::Measure(const Size& available, Renderer*) {
    // 宽度按槽数估：页数少时全列，多了折叠成 首页 + … + 当前 + … + 末页，再加两个箭头
    int n = 0;
    if (count_ > 0) n = (count_ <= 7 ? count_ : 5) + 2;
    const float w = (float)n * (btn_ + gap_);
    return Size{ (std::min)(w > 0.f ? w : 200.f, available.w), btn_ };
}

void PagerControl::Arrange(const Rect& r) {
    rect_ = r;
    rect_.h = (std::min)(rect_.h, btn_);
    LayoutSlots();
}

// 槽位 = 数据槽（页码 / 省略号）两侧各加一个箭头，一起摆进 slots_。
// Go / SetPage / SetPageCount 改完页号都要走这里重排一次，不能只标脏：
// 换了页，折叠结果和当前项都变了，几何必须跟着变。
void PagerControl::LayoutSlots() {
    BuildSlots();
    const int n = (int)slots_.size();
    if (n == 0 || rect_.Empty()) return;

    const int total = n + 2;
    const float totalW = (float)total * btn_ + (float)(total - 1) * gap_;
    float x = rect_.x + (std::max)(0.f, (rect_.w - totalW) * 0.5f);

    std::vector<Slot> laid;
    laid.reserve((size_t)total);

    Slot prev;
    prev.prev = true;
    prev.r = Rect(x, rect_.y, btn_, rect_.h);
    laid.push_back(prev);
    x += btn_ + gap_;

    for (Slot s : slots_) {
        s.r = Rect(x, rect_.y, btn_, rect_.h);
        laid.push_back(s);
        x += btn_ + gap_;
    }

    Slot next;
    next.next = true;
    next.r = Rect(x, rect_.y, btn_, rect_.h);
    laid.push_back(next);

    slots_.swap(laid);
}

int PagerControl::SlotAt(const Point& p) const {
    if (!rect_.Contains(p)) return -1;
    for (int i = 0; i < (int)slots_.size(); ++i)
        if (slots_[(size_t)i].r.Contains(p)) return i;
    return -1;
}

void PagerControl::Go(int page) {
    if (count_ <= 0) return;
    page = (int)Clampf((float)page, 0.f, (float)(count_ - 1));
    if (page == page_) return;
    page_ = page;
    BuildSlots();
    LayoutSlots();
    Invalidate();
    if (onPage_) onPage_(page_);
}

void PagerControl::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    pressed_ = SlotAt(p);
    if (pressed_ >= 0) SetStateBit(ControlState::Pressed, true);
}

void PagerControl::OnPointerUp(const Point& p) {
    const int i = pressed_;
    pressed_ = -1;
    SetStateBit(ControlState::Pressed, false);
    if (i < 0 || i != SlotAt(p)) return;
    const Slot& s = slots_[(size_t)i];
    if (s.prev) Go(page_ - 1);
    else if (s.next) Go(page_ + 1);
    else if (!s.ellipsis && s.page >= 0) Go(s.page);
}

void PagerControl::OnPointerMove(const Point& p) {
    if (Disabled()) return;
    const int i = SlotAt(p);
    if (i == hot_) return;
    hot_ = i;
    Invalidate();
}

void PagerControl::OnPointerLeave() {
    if (hot_ < 0) return;
    hot_ = -1;
    Invalidate();
}

void PagerControl::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty() || slots_.empty()) return;

    // 整块的悬停淡入：Pager 自己收 Hovered 状态，按钮之间仍瞬切保证跟手
    const float hovT = HoverT() > 0.01f ? HoverT() : 1.f;
    const bool dis = Disabled();

    for (int i = 0; i < (int)slots_.size(); ++i) {
        const Slot& s = slots_[(size_t)i];
        const bool atHead = s.prev && page_ <= 0;
        const bool atTail = s.next && page_ >= count_ - 1;
        const bool enabled = !s.ellipsis && !atHead && !atTail;
        const bool cur = (!s.prev && !s.next && !s.ellipsis && s.page == page_);
        const bool hot = (i == hot_) && enabled;
        const bool down = (i == pressed_) && enabled;

        if (cur) {
            dl.FillRound(s.r, radius_, bgCurrent_);
        } else if (hot || down) {
            Color bg = down ? pressBg_ : hoverBg_;
            bg.a *= hovT;
            dl.FillRound(s.r, radius_, bg);
        }

        Color fg = fg_;
        if (dis || !enabled) fg = disabledFg_;
        else if (cur) fg = fgCurrent_;
        else if (s.ellipsis) fg = ellipsisFg_;

        if (s.prev || s.next) {
            // "<" / ">" 用两条短线画，和 TitleBar 的 chevron 同一套画法
            const float cx = s.r.CX();
            const float cy = s.r.CY();
            const float a = 4.f;
            const float dir = s.prev ? -1.f : 1.f;
            dl.Line(Point(cx - a * dir, cy - a), Point(cx + a * dir, cy), 1.f, fg);
            dl.Line(Point(cx + a * dir, cy), Point(cx - a * dir, cy + a), 1.f, fg);
        } else {
            uint32_t th = renderer.AddText(s.text, spec_, s.r.w);
            Rect tb = renderer.TextBounds(th);
            dl.Text(th, Rect(s.r.x, detail::CenterY(s.r, tb.h), s.r.w, tb.h), fg);
        }
    }
}

// ============================ PipsPager ============================

PipsPager::PipsPager() : Control("pipspager") {
    A11y().role = "pips";
}

void PipsPager::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    dotRest_ = s.ColorOf("pips.dot.rest", Color::Hex(0x33000000));
    dotActive_ = s.ColorOf("pips.dot.active", Color::Hex(0xFF0F6CBD));
    dotHot_ = s.ColorOf("pips.dot.hover", Color::Hex(0x55000000));
    arrowFg_ = s.ColorOf("pips.arrow.fg", Color::Hex(0xFF1B1B1B));
    disabledFg_ = s.ColorOf("pips.fg.disabled", Color::Hex(0xFFBDBDBD));
    dot_ = s.Number("pips.dot.size", dot_);
    gap_ = s.Number("pips.gap", gap_);
    radiusHot_ = dot_ * 0.5f;
}

void PipsPager::SetPageCount(int n) {
    count_ = (std::max)(0, n);
    if (page_ >= count_) page_ = (std::max)(0, count_ - 1);
    BuildHits();
    Invalidate();
}

void PipsPager::SetPage(int i) {
    if (count_ <= 0) return;
    i = (int)Clampf((float)i, 0.f, (float)(count_ - 1));
    if (i == page_) return;
    page_ = i;
    BuildHits();
    Invalidate();
}

int PipsPager::WindowStart() const {
    if (count_ <= maxVisible_) return 0;
    const int half = maxVisible_ / 2;
    int start = page_ - half;
    if (start < 0) start = 0;
    if (start > count_ - maxVisible_) start = count_ - maxVisible_;
    return start;
}

Size PipsPager::Measure(const Size& available, Renderer*) {
    const int visible = (count_ > 0) ? (std::min)(count_, maxVisible_) : 0;
    float w = (float)visible * dot_ + (float)(std::max)(0, visible - 1) * gap_;
    if (arrows_) w += (arrowW_ + gap_) * 2.f;
    if (w <= 0.f) w = 120.f;
    return Size{ (std::min)(w, available.w > 0.f ? available.w : w), dot_ * 3.f };
}

void PipsPager::Arrange(const Rect& r) {
    rect_ = r;
    rect_.h = (std::min)(rect_.h, dot_ * 3.f);
    BuildHits();
}

void PipsPager::BuildHits() {
    hits_.clear();
    if (count_ <= 0 || rect_.Empty()) return;

    const int visible = (std::min)(count_, maxVisible_);
    const int start = WindowStart();

    float w = (float)visible * dot_ + (float)(std::max)(0, visible - 1) * gap_;
    if (arrows_) w += (arrowW_ + gap_) * 2.f;

    float x = rect_.x + (std::max)(0.f, (rect_.w - w) * 0.5f);
    const float cy = rect_.CY();

    if (arrows_) {
        Hit h;
        h.kind = Hit::Kind::Prev;
        h.r = Rect(x, cy - arrowW_ * 0.5f, arrowW_, arrowW_);
        hits_.push_back(h);
        x += arrowW_ + gap_;
    }

    for (int i = 0; i < visible; ++i) {
        const int p = start + i;
        // 当前页的点画成 1.5 倍宽的胶囊；后面的点顺次让位
        const float dw = (p == page_) ? dot_ * 1.5f : dot_;
        Hit h;
        h.kind = Hit::Kind::Dot;
        h.page = p;
        h.r = Rect(x, cy - dot_ * 0.5f, dw, dot_);
        hits_.push_back(h);
        x += dw + gap_;
    }

    if (arrows_) {
        Hit h;
        h.kind = Hit::Kind::Next;
        h.r = Rect(x, cy - arrowW_ * 0.5f, arrowW_, arrowW_);
        hits_.push_back(h);
    }
}

int PipsPager::HitAt(const Point& p) const {
    for (int i = 0; i < (int)hits_.size(); ++i) {
        // 点很小，命中区域往外放宽 3px，不然得拿针戳
        if (hits_[(size_t)i].r.Inflate(3.f).Contains(p)) return i;
    }
    return -1;
}

void PipsPager::Go(int page, int hitIndex) {
    if (hitIndex >= 0 && hitIndex < (int)hits_.size()) {
        const Hit& h = hits_[(size_t)hitIndex];
        if (h.kind == Hit::Kind::Prev) page = page_ - 1;
        else if (h.kind == Hit::Kind::Next) page = page_ + 1;
        else page = h.page;
    }
    if (count_ <= 0) return;
    page = (int)Clampf((float)page, 0.f, (float)(count_ - 1));
    if (page == page_) return;
    page_ = page;
    BuildHits();
    Invalidate();
    if (onPage_) onPage_(page_);
}

void PipsPager::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    pressed_ = HitAt(p);
    if (pressed_ >= 0) SetStateBit(ControlState::Pressed, true);
}

void PipsPager::OnPointerUp(const Point& p) {
    const int i = pressed_;
    pressed_ = -1;
    SetStateBit(ControlState::Pressed, false);
    if (i < 0 || i != HitAt(p)) return;
    Go(page_, i);
}

void PipsPager::OnPointerMove(const Point& p) {
    if (Disabled()) return;
    const int i = HitAt(p);
    if (i == hot_) return;
    hot_ = i;
    Invalidate();
}

void PipsPager::OnPointerLeave() {
    if (hot_ < 0) return;
    hot_ = -1;
    Invalidate();
}

void PipsPager::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    (void)renderer;
    if (rect_.Empty() || hits_.empty()) return;

    const bool dis = Disabled();

    for (int i = 0; i < (int)hits_.size(); ++i) {
        const Hit& h = hits_[(size_t)i];
        const bool hot = (i == hot_) && !dis;

        if (h.kind == Hit::Kind::Dot) {
            Color c = (h.page == page_) ? dotActive_ : (hot ? dotHot_ : dotRest_);
            if (dis) c = disabledFg_;
            dl.FillRound(h.r, h.r.h * 0.5f, c);
        } else {
            if (hot) dl.FillRound(h.r, radiusHot_, dotHot_.Mix(dotRest_, 0.6f));
            Color fg = dis ? disabledFg_ : arrowFg_;
            const float cx = h.r.CX();
            const float cy = h.r.CY();
            const float a = 4.f;
            const float dir = (h.kind == Hit::Kind::Prev) ? -1.f : 1.f;
            dl.Line(Point(cx - a * dir, cy - a), Point(cx + a * dir, cy), 1.f, fg);
            dl.Line(Point(cx + a * dir, cy), Point(cx - a * dir, cy + a), 1.f, fg);
        }
    }
}

} // namespace xgui
