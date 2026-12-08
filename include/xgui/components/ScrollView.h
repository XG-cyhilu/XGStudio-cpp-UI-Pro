// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 滚动容器。一个内容子控件，视口裁切 + 平滑滚动 + overlay 滚动条。
//
// Fluent 的滚动条是**浮在内容上**的：收起 2px、悬停 8px（并露出上下箭头）、不占内容尺寸。
// 轴可以单独开：Axis::Y（默认，内容给死宽度）、Axis::X（内容给死高度）、
// Axis::Both（横竖都可滚，右下角两根条会让出位置互不重叠）。
//
// 内容控件的坐标永远是"内容坐标系"：Arrange 时放在 (x, y)，绘制时整体
// PushTranslate(-offsetX, -offsetY)。命中反向映射，事件转发给内容。

#pragma once

#include "xgui/Control.h"

#include <functional>

namespace xgui {

enum class ScrollAxis { Y, X, Both };

class ScrollView : public Control {
public:
    ScrollView();
    // 拥有内容：SetContent 之后这个 ScrollView 负责 delete，宿主别再管。
    // （嵌套滚动容器会层层套，所有权跟着"谁 SetContent 谁负责"最不容易漏。）
    ~ScrollView() override;

    void SetContent(Control* c);
    Control* Content() const { return content_; }

    // 固定尺寸（<=0 表示吃掉可用尺寸）
    void SetFixedHeight(float h) { fixedH_ = h; }
    void SetFixedWidth(float w) { fixedW_ = w; }
    // 可滚的轴。默认只滚纵向：内容宽度 = 视口宽度。
    void SetAxis(ScrollAxis a) { axis_ = a; Invalidate(); }
    ScrollAxis Axis() const { return axis_; }
    bool CanScrollX() const { return (axis_ == ScrollAxis::X || axis_ == ScrollAxis::Both); }
    bool CanScrollY() const { return (axis_ == ScrollAxis::Y || axis_ == ScrollAxis::Both); }
    // 卡片底：ListView 这类需要一个可见边界；整页滚动容器不要开
    void SetCard(bool on) { card_ = on; }

    float Offset() const { return offsetY_; }
    float OffsetX() const { return offsetX_; }
    // 祖先链上的浮层摆位靠它把内容坐标折成屏幕坐标
    float ScrollOffset() const override { return offsetY_; }
    float ScrollOffsetX() const override { return offsetX_; }
    float MaxOffset() const;
    float MaxOffsetX() const;
    float ViewportHeight() const { return rect_.h; }
    float ViewportWidth() const { return rect_.w; }
    // 内容坐标系里当前可见的那一段（VirtualList 拿它算可见行）
    Rect ViewportInContent() const;

    void ScrollTo(float y);          // 立即
    void ScrollToSmooth(float y);    // 走到 target_，由 Tick 追
    void ScrollBy(float dy);
    void ScrollToX(float x);
    void ScrollToXSmooth(float x);
    void ScrollByX(float dx);
    void ScrollIntoView(const Control* c);
    // 内容自己算出了新高度（虚拟列表按实测行高回填时）：立刻同步滚动条与可滚范围。
    // 不走 Measure 是为了避免在绘制途中重新量整棵树。
    void SetContentHeight(float h);
    void SetContentWidth(float w);

    // 偏移真的变了才回调一次。宿主的浮层是按屏幕坐标摆的，滚起来就错位，
    // 接在这里统一收起（Fluent 的浮层也是滚一下就收）。
    void SetOnScroll(std::function<void()> f) { onScroll_ = std::move(f); }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    bool Tick(float dt) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;

    Rect DamageBounds(const Renderer& renderer) const override;
    bool Interactive() const override { return true; }
    int CursorKind() const override { return scrollbarHot_ || dragging_ ? 1 : 0; }
    bool OnWheel(const Point& p, float delta) override;
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerLeave() override;
    void OnStyleChanged() override;

private:
    void Recompute(float contentW, float contentH);
    Rect ThumbRectV() const;
    Rect TrackRectV() const;
    // 展开态（悬停/拖动）才让出上下两颗箭头的位置
    float ArrowH() const { return fade_ > 0.5f ? 12.f : 0.f; }
    Rect ArrowRectV(bool up) const;
    Rect ThumbRectH() const;
    Rect TrackRectH() const;
    Point ToContent(const Point& p) const;
    float BarThickness() const { return barWidth_ + (barWidthHot_ - barWidth_) * fade_; }

    Control* content_ = nullptr;
    ScrollAxis axis_ = ScrollAxis::Y;
    float fixedH_ = 0.f;
    float fixedW_ = 0.f;
    float contentH_ = 0.f;
    float contentW_ = 0.f;
    float offsetY_ = 0.f;   // 纵向已滚
    float targetY_ = 0.f;
    float offsetX_ = 0.f;   // 横向已滚
    float targetX_ = 0.f;

    bool scrollbarHot_ = false;      // 竖条悬停
    bool scrollbarHotX_ = false;     // 横条悬停
    bool dragging_ = false;          // 竖条拖动
    bool draggingX_ = false;         // 横条拖动
    // 最后一次指针位置（屏幕坐标）。滚动时用它给内容重发一次 move，
    // 否则鼠标不动、内容滚动后，行 hover 会留在旧的那一行上。
    Point lastPt_{};
    bool hasPt_ = false;
    float grab_ = 0.f;
    float grabX_ = 0.f;
    float fade_ = 0.f;          // 滚动条显隐（0 收起 / 1 悬停或拖动）
    float fadeX_ = 0.f;

    Color thumbColor_;
    Color thumbHotColor_;
    Color cardColor_;
    Color strokeColor_;
    bool card_ = false;
    std::function<void()> onScroll_;
    float barWidth_ = 2.f;
    float barWidthHot_ = 8.f;
};

} // namespace xgui
