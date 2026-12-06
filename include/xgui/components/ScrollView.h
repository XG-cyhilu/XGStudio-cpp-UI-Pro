// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 滚动容器。一个内容子控件，视口裁切 + 平滑滚动 + overlay 滚动条。
//
// Fluent 的滚动条是**浮在内容上**的：收起 4px、悬停 8px、不占内容宽度。
// 内容宽度因此始终是视口宽度，横向不出现滚动条（本期只做纵向）。
//
// 内容控件的坐标永远是"内容坐标系"：Arrange 时放在 (x, y)，绘制时整体
// PushTranslate(0, -offset)。命中反向映射，事件转发给内容。

#pragma once

#include "xgui/Control.h"

#include <functional>

namespace xgui {

class ScrollView : public Control {
public:
    ScrollView();
    // 拥有内容：SetContent 之后这个 ScrollView 负责 delete，宿主别再管。
    // （嵌套滚动容器会层层套，所有权跟着"谁 SetContent 谁负责"最不容易漏。）
    ~ScrollView() override;

    void SetContent(Control* c);
    Control* Content() const { return content_; }

    // 固定高度（<=0 表示吃掉可用高度）
    void SetFixedHeight(float h) { fixedH_ = h; }
    // 卡片底：ListView 这类需要一个可见边界；整页滚动容器不要开
    void SetCard(bool on) { card_ = on; }

    float Offset() const { return offset_; }
    // 祖先链上的浮层摆位靠它把内容坐标折成屏幕坐标
    float ScrollOffset() const override { return offset_; }
    float MaxOffset() const;
    float ViewportHeight() const { return rect_.h; }
    // 内容坐标系里当前可见的那一段（VirtualList 拿它算可见行）
    Rect ViewportInContent() const;

    void ScrollTo(float y);          // 立即
    void ScrollToSmooth(float y);    // 走到 target_，由 Tick 追
    void ScrollBy(float dy);
    void ScrollIntoView(const Control* c);
    // 内容自己算出了新高度（虚拟列表按实测行高回填时）：立刻同步滚动条与可滚范围。
    // 不走 Measure 是为了避免在绘制途中重新量整棵树。
    void SetContentHeight(float h);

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
    void Recompute(float contentH);
    Rect ThumbRect() const;
    Rect TrackRect() const;
    Point ToContent(const Point& p) const;

    Control* content_ = nullptr;
    float fixedH_ = 0.f;
    float contentH_ = 0.f;
    float offset_ = 0.f;
    float target_ = 0.f;

    bool scrollbarHot_ = false;
    bool dragging_ = false;
    float grab_ = 0.f;
    float fade_ = 0.f;          // 滚动条显隐（0 收起 / 1 悬停或拖动）

    Color thumbColor_;
    Color thumbHotColor_;
    Color cardColor_;
    Color strokeColor_;
    bool card_ = false;
    std::function<void()> onScroll_;
    float barWidth_ = 3.f;
    float barWidthHot_ = 8.f;
};

} // namespace xgui
