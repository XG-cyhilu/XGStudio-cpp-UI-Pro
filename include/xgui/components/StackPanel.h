// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// StackPanel：一维排布容器，垂直/水平、统一间距、可选内边距。
//
// 它同时是"控件级虚拟化"的地基：虚拟列表里的每一项往往是"几行文字 + 几个
// 按钮"的组合，没有这个容器就只能给每种组合写一个专用 Control。
//
// 父子布局由 Panel 负责（子控件的拥有权、主题继承、指针转发、递归绘制），
// 这里只管"按主轴一个接一个摆"。

#pragma once

#include "xgui/Panel.h"

#include <unordered_map>
#include <unordered_set>

namespace xgui {

class StackPanel : public Panel {
public:
    enum class Orientation { Vertical, Horizontal };

    StackPanel();

    void SetOrientation(Orientation o) {
        orient_ = o;
        Invalidate();
    }
    Orientation GetOrientation() const { return orient_; }
    void SetGap(float g) {
        gap_ = g;
        Invalidate();
    }
    float Gap() const { return gap_; }
    // 背景卡片：圆角 + surface.overlay 填充 + 可选 1px 描边
    void SetCard(bool on, float radius = 8.f) {
        card_ = on;
        radius_ = radius;
        Invalidate();
    }
    // 钉死某个子控件的**主轴**尺寸（水平时是宽，垂直时是高）。
    // 图标按钮那种"内容宽不等于它该占的宽"的格子靠这个。
    void SetChildFixedMain(Control* c, float v) {
        if (c) fixedMain_[c] = v;
        Invalidate();
    }
    // 交叉轴上居中（水平排列时的分隔线、图标按钮）。默认贴顶。
    void SetChildCrossCenter(Control* c) {
        if (c) crossCenter_.insert(c);
        Invalidate();
    }

protected:
    Size MeasureCore(const Size& available, Renderer* renderer) override;
    void ArrangeCore(const Rect& inner) override;
    void PaintCore(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;

private:
    // 按方向改造可用空间再量：垂直排布时高度是不受限的
    Size ChildMeasureAxis(Control* c, const Size& inner, Renderer* renderer);

    Orientation orient_ = Orientation::Vertical;
    float gap_ = 8.f;
    bool card_ = false;
    float radius_ = 8.f;
    Color cardColor_;
    Color strokeColor_;
    // 被钉死主轴尺寸的子控件
    std::unordered_map<Control*, float> fixedMain_;
    // 交叉轴居中的子控件
    std::unordered_set<Control*> crossCenter_;
};

} // namespace xgui
