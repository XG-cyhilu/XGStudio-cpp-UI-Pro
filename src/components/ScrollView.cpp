// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/ScrollView.h"

#include "xgui/Renderer.h"

#include <algorithm>
#include <cmath>

namespace xgui {

namespace {
constexpr float kWheelStep = 72.f;    // 一格滚轮的位移，和画廊一致
constexpr float kSmoothTau = 0.055f;  // 平滑滚动的指数时间常数（秒）
constexpr float kFadeSpeed = 0.09f;   // 滚动条淡入淡出的时间常数
} // namespace

ScrollView::ScrollView() : Control("scrollview") {
    A11y().role = "pane";
}

ScrollView::~ScrollView() {
    // SetContent 之后所有权归我：contents 可能是 VirtualList / VirtualStack，
    // 而它们又持有自己的内容，链式析构才不会漏。
    if (content_ && content_->Parent() == this) {
        RemoveChild(content_);
        delete content_;
    }
    content_ = nullptr;
}

void ScrollView::SetContent(Control* c) {
    if (content_ == c) return;
    if (content_ && content_->Parent() == this) RemoveChild(content_);
    content_ = c;
    if (content_) {
        AddChild(content_);
        content_->AttachTheme(GetTheme());
    }
    Invalidate();
}

void ScrollView::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    thumbColor_ = s.ColorOf("scrollbar.thumb", Color::Hex(0x38000000));
    thumbHotColor_ = s.ColorOf("scrollbar.thumb.hover", Color::Hex(0x5C000000));
    barWidth_ = s.Number("bar.width", 3.f);
    barWidthHot_ = s.Number("bar.width.hover", 8.f);
    cardColor_ = s.ColorOf("surface.card", Color::Hex(0xFFFFFFFF));
    strokeColor_ = s.ColorOf("stroke.subtle", Color::Hex(0xFFE0E0E0));
}

Size ScrollView::Measure(const Size& available, Renderer* r) {
    contentH_ = 0.f;
    if (content_) {
        // 内容按"宽度给死、高度无限"来量；它自己决定有多长
        const Size want = content_->Measure(Size{ available.w, 1e6f }, r);
        contentH_ = want.h;
    }
    const float h = fixedH_ > 0.f ? fixedH_ : (std::max)(0.f, available.h);
    return Size{ available.w, h };
}

void ScrollView::Arrange(const Rect& r) {
    rect_ = r;
    if (content_) content_->Arrange(Rect(r.x, r.y, r.w, contentH_));
    Recompute(contentH_);
}

void ScrollView::Recompute(float contentH) {
    contentH_ = contentH;
    const float maxOff = (std::max)(0.f, contentH_ - rect_.h);
    offset_ = Clampf(offset_, 0.f, maxOff);
    target_ = Clampf(target_, 0.f, maxOff);
}

void ScrollView::SetContentHeight(float h) {
    if (std::fabs(h - contentH_) < 0.5f) return;
    Recompute(h);
    Invalidate();
}

float ScrollView::MaxOffset() const {
    return (std::max)(0.f, contentH_ - rect_.h);
}

Rect ScrollView::ViewportInContent() const {
    return Rect(rect_.x, rect_.y + offset_, rect_.w, rect_.h);
}

Rect ScrollView::TrackRect() const {
    const float w = barWidth_ + (barWidthHot_ - barWidth_) * fade_;
    return Rect(rect_.R() - w - 2.f, rect_.y + 2.f, w, (std::max)(0.f, rect_.h - 4.f));
}

Rect ScrollView::ThumbRect() const {
    const Rect track = TrackRect();
    const float maxOff = MaxOffset();
    if (maxOff <= 0.f || track.h < 24.f) return Rect();
    const float ratio = Clampf(rect_.h / (std::max)(1.f, contentH_), 0.f, 1.f);
    const float thumbH = (std::max)(32.f, track.h * ratio);
    const float k = maxOff > 0.f ? offset_ / maxOff : 0.f;
    return Rect(track.x, track.y + (track.h - thumbH) * k, track.w, thumbH);
}

Point ScrollView::ToContent(const Point& p) const {
    return Point(p.x, p.y + offset_);
}

void ScrollView::ScrollTo(float y) {
    const float maxOff = MaxOffset();
    const float next = Clampf(y, 0.f, maxOff);
    const bool moved = std::fabs(next - offset_) > 0.01f;
    offset_ = next;
    target_ = next;
    if (moved && onScroll_) onScroll_();
    Invalidate();
}

void ScrollView::ScrollToSmooth(float y) {
    target_ = Clampf(y, 0.f, MaxOffset());
    Invalidate();
}

void ScrollView::ScrollBy(float dy) {
    ScrollToSmooth(target_ + dy);
}

void ScrollView::ScrollIntoView(const Control* c) {
    if (!c) return;
    const Rect b = c->Bounds();
    const float top = b.y - rect_.y;
    const float bottom = top + b.h;
    if (top < offset_) ScrollToSmooth(top - 8.f);
    else if (bottom > offset_ + rect_.h) ScrollToSmooth(bottom - rect_.h + 8.f);
}

bool ScrollView::Tick(float dt) {
    bool moved = false;
    // 内容里的动画也要推：复选框打勾、嵌套列表追平滑位置都靠这里，
    // 否则深层控件永远不会动（它们不在宿主的遍历表里）。
    if (content_) {
        if (content_->TickAnimation(dt)) moved = true;
        if (content_->Tick(dt)) moved = true;
    }
    if (std::fabs(target_ - offset_) > 0.05f) {
        const float k = 1.f - std::exp(-dt / kSmoothTau);
        offset_ += (target_ - offset_) * k;
        if (std::fabs(target_ - offset_) < 0.4f) offset_ = target_;
        if (onScroll_) onScroll_();
        moved = true;
    }
    // 滚动条显隐
    const float want = (dragging_ || scrollbarHot_) ? 1.f : 0.f;
    if (std::fabs(fade_ - want) > 0.004f) {
        const float k = 1.f - std::exp(-dt / kFadeSpeed);
        fade_ += (want - fade_) * k;
        moved = true;
    } else if (fade_ != want) {
        fade_ = want;
        moved = true;
    }
    return moved;
}

void ScrollView::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    if (rect_.Empty()) return;

    // 可选卡片底：ListView 这类要有个边界，纯滚动容器（比如整页）就不要。
    // 用 surface.overlay 而不是 surface.card：card 是"内容卡片"的语义，
    // 而且演示环境的 theme.xml 会把 card 钉成白色，深色下就成一块白板了。
    if (card_) {
        dl.FillRound(rect_, 8.f, style.ColorOf("surface.overlay", Color::Hex(0xFFFFFFFF)));
        dl.StrokeRound(rect_, 8.f, 1.f, style.ColorOf("stroke.subtle", Color::Hex(0xFFE0E0E0)));
    }

    dl.PushClip(rect_);
    if (content_) {
        dl.PushTranslate(0.f, -offset_);
        content_->Paint(renderer, dl, content_->Style());
        dl.PopTransform();
    }
    dl.PopClip();

    // overlay 滚动条：常驻一根细条（静止时 3px、半透明），悬停/拖动变粗变深。
    // Win11 就是这个观感：彻底隐藏会让人怀疑"这页到底能不能滚"。
    if (MaxOffset() > 0.f) {
        const Rect thumb = ThumbRect();
        if (!thumb.Empty()) {
            const float k = Clampf(fade_, 0.f, 1.f);
            Color c = thumbColor_.Mix(thumbHotColor_, k);
            // 静止留 60% 的不透明度：看得见"可以滚"，又不抢内容
            c.a *= 0.6f + 0.4f * k;
            dl.FillRound(thumb, thumb.w * 0.5f, c);
        }
    }
}

Rect ScrollView::DamageBounds(const Renderer&) const {
    return rect_;
}

bool ScrollView::OnWheel(const Point& p, float delta) {
    // 内容优先：里面可能还嵌着一个自己能滚的列表。它不吃了才轮到这一层。
    if (content_ && content_->OnWheel(ToContent(p), delta)) return true;
    if (MaxOffset() <= 0.f) return false;
    ScrollBy(-delta * kWheelStep);
    return true;
}

void ScrollView::OnPointerDown(const Point& p) {
    if (MaxOffset() <= 0.f) {
        if (content_) content_->OnPointerDown(ToContent(p));
        return;
    }
    const Rect thumb = ThumbRect();
    if (!thumb.Empty() && thumb.Inflate(2.f).Contains(p)) {
        dragging_ = true;
        grab_ = p.y - thumb.y;
        SetStateBit(ControlState::Pressed, true);
        Invalidate();
        return;
    }
    // 点在轨道上但不是 thumb：翻页（Fluent 是整页跳）
    if (TrackRect().Contains(p)) {
        ScrollToSmooth(target_ + (p.y < thumb.y ? -rect_.h : rect_.h));
        return;
    }
    if (content_) content_->OnPointerDown(ToContent(p));
}

void ScrollView::OnPointerMove(const Point& p) {
    if (dragging_) {
        const Rect track = TrackRect();
        const Rect thumb = ThumbRect();
        const float span = track.h - thumb.h;
        if (span > 1.f) {
            const float k = Clampf((p.y - grab_ - track.y) / span, 0.f, 1.f);
            ScrollTo(k * MaxOffset());
        }
        return;
    }
    const bool hot = MaxOffset() > 0.f && TrackRect().Inflate(4.f).Contains(p);
    if (hot != scrollbarHot_) {
        scrollbarHot_ = hot;
        Invalidate();
    }
    if (content_) content_->OnPointerMove(ToContent(p));
}

void ScrollView::OnPointerUp(const Point& p) {
    if (dragging_) {
        dragging_ = false;
        SetStateBit(ControlState::Pressed, false);
        Invalidate();
        return;
    }
    if (content_) content_->OnPointerUp(ToContent(p));
}

void ScrollView::OnPointerLeave() {
    if (scrollbarHot_) {
        scrollbarHot_ = false;
        Invalidate();
    }
    // 内容也要知道指针出去了，否则行的 hover 底色会留在原地
    if (content_) content_->OnPointerLeave();
}

} // namespace xgui
