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
constexpr float kInfinite = 1e6f;
constexpr float kThumbMin = 32.f;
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
    barWidth_ = s.Number("bar.width", 2.f);
    barWidthHot_ = s.Number("bar.width.hover", 8.f);
    cardColor_ = s.ColorOf("surface.card", Color::Hex(0xFFFFFFFF));
    strokeColor_ = s.ColorOf("stroke.subtle", Color::Hex(0xFFE0E0E0));
}

Size ScrollView::Measure(const Size& available, Renderer* r) {
    contentH_ = 0.f;
    contentW_ = 0.f;
    // 能滚的轴给无限，让内容自己决定有多长；不能滚的轴给死视口尺寸。
    Size avail = available;
    if (CanScrollX()) avail.w = kInfinite;
    if (CanScrollY()) avail.h = kInfinite;
    if (content_) {
        const Size want = content_->Measure(avail, r);
        contentW_ = want.w;
        contentH_ = want.h;
    }
    const bool boundedW = available.w > 0.f && available.w < 1e5f;
    const bool boundedH = available.h > 0.f && available.h < 1e5f;
    const float w = fixedW_ > 0.f ? fixedW_ : (boundedW ? available.w : contentW_);
    const float h = fixedH_ > 0.f ? fixedH_ : (boundedH ? available.h : contentH_);
    return Size{ w, h };
}

void ScrollView::Arrange(const Rect& r) {
    rect_ = r;
    if (content_) {
        // 能滚的轴：内容至少铺满视口（否则滚动范围里会出现"内容比视口短"的怪态）
        const float cw = CanScrollX() ? (std::max)(contentW_, r.w) : r.w;
        const float ch = CanScrollY() ? (std::max)(contentH_, r.h) : r.h;
        content_->Arrange(Rect(r.x, r.y, cw, ch));
    }
    Recompute(contentW_, contentH_);
}

void ScrollView::Recompute(float contentW, float contentH) {
    contentW_ = contentW;
    contentH_ = contentH;
    const float maxY = (std::max)(0.f, contentH_ - rect_.h);
    const float maxX = (std::max)(0.f, contentW_ - rect_.w);
    offsetY_ = Clampf(offsetY_, 0.f, maxY);
    targetY_ = Clampf(targetY_, 0.f, maxY);
    offsetX_ = Clampf(offsetX_, 0.f, maxX);
    targetX_ = Clampf(targetX_, 0.f, maxX);
}

void ScrollView::SetContentHeight(float h) {
    if (std::fabs(h - contentH_) < 0.5f) return;
    Recompute(contentW_, h);
    Invalidate();
}

void ScrollView::SetContentWidth(float w) {
    if (std::fabs(w - contentW_) < 0.5f) return;
    Recompute(w, contentH_);
    Invalidate();
}

float ScrollView::MaxOffset() const {
    return (std::max)(0.f, contentH_ - rect_.h);
}

float ScrollView::MaxOffsetX() const {
    return (std::max)(0.f, contentW_ - rect_.w);
}

Rect ScrollView::ViewportInContent() const {
    // VirtualList 只用 y；横向偏移留给命中映射自己算。
    return Rect(rect_.x, rect_.y + offsetY_, rect_.w, rect_.h);
}

// 竖条贴右边；横条贴底边。两根同时出现时各自让出对方的粗细，
// 右下角留一个 8x8 的空档，不叠成一个 L 形疙瘩。
Rect ScrollView::TrackRectV() const {
    const float t = BarThickness();
    const float bottomPad = MaxOffsetX() > 0.f ? t + 4.f : 2.f;
    return Rect(rect_.R() - t - 2.f, rect_.y + 2.f, t,
                (std::max)(0.f, rect_.h - 2.f - bottomPad));
}

Rect ScrollView::TrackRectH() const {
    const float t = BarThickness();
    const float rightPad = MaxOffset() > 0.f ? t + 4.f : 2.f;
    return Rect(rect_.x + 2.f, rect_.B() - t - 2.f,
                (std::max)(0.f, rect_.w - 2.f - rightPad), t);
}

Rect ScrollView::ArrowRectV(bool up) const {
    const Rect track = TrackRectV();
    if (fade_ <= 0.5f || track.h < 48.f) return Rect();
    return Rect(track.x - 4.f, up ? track.y : track.B() - 12.f, 12.f, 12.f);
}

Rect ScrollView::ThumbRectV() const {
    const Rect track = TrackRectV();
    const float maxOff = MaxOffset();
    if (maxOff <= 0.f || track.h < 24.f) return Rect();
    // 展开时上下让出箭头，thumb 在中间那段里跑
    const float ah = ArrowH();
    const float areaY = track.y + ah;
    const float areaH = (std::max)(1.f, track.h - ah * 2.f);
    const float ratio = Clampf(rect_.h / (std::max)(1.f, contentH_), 0.f, 1.f);
    const float thumbH = (std::max)(kThumbMin, areaH * ratio);
    const float k = offsetY_ / maxOff;
    return Rect(track.x, areaY + (areaH - thumbH) * k, track.w, (std::min)(thumbH, areaH));
}

Rect ScrollView::ThumbRectH() const {
    const Rect track = TrackRectH();
    const float maxOff = MaxOffsetX();
    if (maxOff <= 0.f || track.w < 24.f) return Rect();
    const float ratio = Clampf(rect_.w / (std::max)(1.f, contentW_), 0.f, 1.f);
    const float thumbW = (std::max)(kThumbMin, track.w * ratio);
    const float k = offsetX_ / maxOff;
    return Rect(track.x + (track.w - thumbW) * k, track.y, thumbW, track.h);
}

Point ScrollView::ToContent(const Point& p) const {
    return Point(p.x + offsetX_, p.y + offsetY_);
}

void ScrollView::ScrollTo(float y) {
    const float maxOff = MaxOffset();
    const float next = Clampf(y, 0.f, maxOff);
    const bool moved = std::fabs(next - offsetY_) > 0.01f;
    offsetY_ = next;
    targetY_ = next;
    if (moved && onScroll_) onScroll_();
    Invalidate();
}

void ScrollView::ScrollToSmooth(float y) {
    targetY_ = Clampf(y, 0.f, MaxOffset());
    Invalidate();
}

void ScrollView::ScrollBy(float dy) {
    ScrollToSmooth(targetY_ + dy);
}

void ScrollView::ScrollToX(float x) {
    const float maxOff = MaxOffsetX();
    const float next = Clampf(x, 0.f, maxOff);
    const bool moved = std::fabs(next - offsetX_) > 0.01f;
    offsetX_ = next;
    targetX_ = next;
    if (moved && onScroll_) onScroll_();
    Invalidate();
}

void ScrollView::ScrollToXSmooth(float x) {
    targetX_ = Clampf(x, 0.f, MaxOffsetX());
    Invalidate();
}

void ScrollView::ScrollByX(float dx) {
    ScrollToXSmooth(targetX_ + dx);
}

void ScrollView::ScrollIntoView(const Control* c) {
    if (!c) return;
    const Rect b = c->Bounds();
    const float top = b.y - rect_.y;
    const float bottom = top + b.h;
    if (top < offsetY_) ScrollToSmooth(top - 8.f);
    else if (bottom > offsetY_ + rect_.h) ScrollToSmooth(bottom - rect_.h + 8.f);

    if (CanScrollX()) {
        const float left = b.x - rect_.x;
        const float right = left + b.w;
        if (left < offsetX_) ScrollToXSmooth(left - 8.f);
        else if (right > offsetX_ + rect_.w) ScrollToXSmooth(right - rect_.w + 8.f);
    }
}

bool ScrollView::Tick(float dt) {
    bool moved = false;
    // 内容里的动画也要推：复选框打勾、嵌套列表追平滑位置都靠这里，
    // 否则深层控件永远不会动（它们不在宿主的遍历表里）。
    if (content_) {
        if (content_->TickAnimation(dt)) moved = true;
        if (content_->Tick(dt)) moved = true;
    }
    const float k = 1.f - std::exp(-dt / kSmoothTau);
    if (std::fabs(targetY_ - offsetY_) > 0.05f) {
        offsetY_ += (targetY_ - offsetY_) * k;
        if (std::fabs(targetY_ - offsetY_) < 0.4f) offsetY_ = targetY_;
        if (onScroll_) onScroll_();
        moved = true;
    }
    if (std::fabs(targetX_ - offsetX_) > 0.05f) {
        offsetX_ += (targetX_ - offsetX_) * k;
        if (std::fabs(targetX_ - offsetX_) < 0.4f) offsetX_ = targetX_;
        if (onScroll_) onScroll_();
        moved = true;
    }
    // 内容跟着滚了，指针没动但"指针底下是哪个控件"变了：
    // 用最后已知的指针位置再发一次 move，行 hover / 时停提示才会跟到新内容上。
    if (moved && hasPt_ && content_) content_->OnPointerMove(ToContent(lastPt_));
    // 滚动条显隐：两根条各自独立，悬停哪根亮哪根
    const float kf = 1.f - std::exp(-dt / kFadeSpeed);
    const float wantV = (dragging_ || scrollbarHot_) ? 1.f : 0.f;
    const float wantH = (draggingX_ || scrollbarHotX_) ? 1.f : 0.f;
    if (std::fabs(fade_ - wantV) > 0.004f) {
        fade_ += (wantV - fade_) * kf;
        moved = true;
    } else if (fade_ != wantV) {
        fade_ = wantV;
        moved = true;
    }
    if (std::fabs(fadeX_ - wantH) > 0.004f) {
        fadeX_ += (wantH - fadeX_) * kf;
        moved = true;
    } else if (fadeX_ != wantH) {
        fadeX_ = wantH;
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
        dl.PushTranslate(-offsetX_, -offsetY_);
        content_->Paint(renderer, dl, content_->Style());
        dl.PopTransform();
    }
    dl.PopClip();

    // overlay 滚动条：常驻一根细条（静止时 3px、半透明），悬停/拖动变粗变深。
    // Win11 就是这个观感：彻底隐藏会让人怀疑"这页到底能不能滚"。
    const Color base = thumbColor_;
    const Color hot = thumbHotColor_;
    if (MaxOffset() > 0.f) {
        const Rect thumb = ThumbRectV();
        if (!thumb.Empty()) {
            const float k = Clampf(fade_, 0.f, 1.f);
            Color c = base.Mix(hot, k);
            c.a *= 0.6f + 0.4f * k;
            dl.FillRound(thumb, thumb.w * 0.5f, c);
        }
        // 展开态：上下两颗箭头 + 一根 2px 轨道，Win10/UWP 的观感
        if (fade_ > 0.5f) {
            const float t = (fade_ - 0.5f) * 2.f;
            const Rect track = TrackRectV();
            const Rect up = ArrowRectV(true);
            const Rect down = ArrowRectV(false);
            if (!up.Empty() && !down.Empty()) {
                Color line = hot;
                line.a *= 0.20f * t;
                dl.FillRound(Rect(up.CX() - 1.f, up.B(), 2.f, down.y - up.B()), 1.f, line);
                Color af = hot;
                af.a *= t;
                const float a = 4.f;
                const float cx = up.CX();
                const float cy = up.CY();
                dl.Line(Point(cx - a, cy + 2.f), Point(cx, cy - 2.f), 1.f, af);
                dl.Line(Point(cx, cy - 2.f), Point(cx + a, cy + 2.f), 1.f, af);
                const float cy2 = down.CY();
                dl.Line(Point(cx - a, cy2 - 2.f), Point(cx, cy2 + 2.f), 1.f, af);
                dl.Line(Point(cx, cy2 + 2.f), Point(cx + a, cy2 - 2.f), 1.f, af);
            }
        }
    }
    if (MaxOffsetX() > 0.f) {
        const Rect thumb = ThumbRectH();
        if (!thumb.Empty()) {
            const float k = Clampf(fadeX_, 0.f, 1.f);
            Color c = base.Mix(hot, k);
            c.a *= 0.6f + 0.4f * k;
            dl.FillRound(thumb, thumb.h * 0.5f, c);
        }
    }
}

Rect ScrollView::DamageBounds(const Renderer&) const {
    return rect_;
}

bool ScrollView::OnWheel(const Point& p, float delta) {
    // 内容优先：里面可能还嵌着一个自己能滚的列表。它不吃了才轮到这一层。
    if (content_ && content_->OnWheel(ToContent(p), delta)) return true;
    if (MaxOffset() > 0.f) {
        ScrollBy(-delta * kWheelStep);
        return true;
    }
    // 纵着没得滚但横着有（比如一排横排卡片）：滚轮直接给横向，
    // 免得用户以为这地方不能滚。
    if (MaxOffsetX() > 0.f) {
        ScrollByX(-delta * kWheelStep);
        return true;
    }
    return false;
}

void ScrollView::OnPointerDown(const Point& p) {
    const bool canY = MaxOffset() > 0.f;
    const bool canX = MaxOffsetX() > 0.f;
    if (!canY && !canX) {
        if (content_) content_->OnPointerDown(ToContent(p));
        return;
    }
    if (canY) {
        // 展开态的上下箭头先接：点它按一小步走（WinUI 的箭头就是这个手感，
        // 不是翻一页，翻页留给点轨道空白）
        const Rect up = ArrowRectV(true);
        const Rect down = ArrowRectV(false);
        if (!up.Empty() && up.Inflate(2.f).Contains(p)) {
            ScrollBy(-64.f);
            Invalidate();
            return;
        }
        if (!down.Empty() && down.Inflate(2.f).Contains(p)) {
            ScrollBy(64.f);
            Invalidate();
            return;
        }
        const Rect thumb = ThumbRectV();
        if (!thumb.Empty() && thumb.Inflate(2.f).Contains(p)) {
            dragging_ = true;
            grab_ = p.y - thumb.y;
            SetStateBit(ControlState::Pressed, true);
            Invalidate();
            return;
        }
    }
    if (canX) {
        const Rect thumb = ThumbRectH();
        if (!thumb.Empty() && thumb.Inflate(2.f).Contains(p)) {
            draggingX_ = true;
            grabX_ = p.x - thumb.x;
            SetStateBit(ControlState::Pressed, true);
            Invalidate();
            return;
        }
    }
    // 点在轨道上但不是 thumb：翻页（Fluent 是整页跳）
    if (canY && TrackRectV().Contains(p)) {
        ScrollToSmooth(targetY_ + (p.y < ThumbRectV().y ? -rect_.h : rect_.h));
        return;
    }
    if (canX && TrackRectH().Contains(p)) {
        ScrollToXSmooth(targetX_ + (p.x < ThumbRectH().x ? -rect_.w : rect_.w));
        return;
    }
    if (content_) content_->OnPointerDown(ToContent(p));
}

void ScrollView::OnPointerMove(const Point& p) {
    lastPt_ = p;
    hasPt_ = true;
    if (dragging_) {
        const Rect track = TrackRectV();
        const Rect thumb = ThumbRectV();
        const float span = track.h - thumb.h;
        if (span > 1.f) ScrollTo(Clampf((p.y - grab_ - track.y) / span, 0.f, 1.f) * MaxOffset());
        return;
    }
    if (draggingX_) {
        const Rect track = TrackRectH();
        const Rect thumb = ThumbRectH();
        const float span = track.w - thumb.w;
        if (span > 1.f) ScrollToX(Clampf((p.x - grabX_ - track.x) / span, 0.f, 1.f) * MaxOffsetX());
        return;
    }
    const bool hotY = MaxOffset() > 0.f && TrackRectV().Inflate(4.f).Contains(p);
    const bool hotX = MaxOffsetX() > 0.f && TrackRectH().Inflate(4.f).Contains(p);
    if (hotY != scrollbarHot_ || hotX != scrollbarHotX_) {
        scrollbarHot_ = hotY;
        scrollbarHotX_ = hotX;
        Invalidate();
    }
    if (content_) content_->OnPointerMove(ToContent(p));
}

void ScrollView::OnPointerUp(const Point& p) {
    if (dragging_ || draggingX_) {
        dragging_ = false;
        draggingX_ = false;
        SetStateBit(ControlState::Pressed, false);
        Invalidate();
        return;
    }
    if (content_) content_->OnPointerUp(ToContent(p));
}

void ScrollView::OnPointerLeave() {
    hasPt_ = false;
    if (scrollbarHot_ || scrollbarHotX_) {
        scrollbarHot_ = false;
        scrollbarHotX_ = false;
        Invalidate();
    }
    // 内容也要知道指针出去了，否则行的 hover 底色会留在原地
    if (content_) content_->OnPointerLeave();
}

} // namespace xgui
