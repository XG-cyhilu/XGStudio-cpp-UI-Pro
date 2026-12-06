// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// StackPanel：最朴素的排布容器，垂直/水平、固定间距、可选内边距。
//
// 它同时是"控件级虚拟化"的地基：虚拟列表里的每一项往往是"几行文字 + 几个
// 按钮"的组合，没有这个容器就只能给每种组合写一个专用 Control。
//
// 注意：这里的子控件坐标是**绝对坐标**（和画廊、ScrollView 一致），
// Arrange 时把父矩形的原点加上去，不引入相对坐标。

#pragma once

#include "xgui/Control.h"

#include <unordered_map>
#include <unordered_set>

namespace xgui {

class StackPanel : public Control {
public:
    enum class Orientation { Vertical, Horizontal };

    StackPanel();
    // 拥有子控件：这个容器是用来"当场组装一段界面"的，子控件没有别的主人。
    // 别把已经归别人管的控件 AddChild 进来，会双重释放。
    ~StackPanel() override;

    void SetOrientation(Orientation o) { orient_ = o; }
    Orientation GetOrientation() const { return orient_; }
    void SetGap(float g) { gap_ = g; }
    float Gap() const { return gap_; }
    void SetPadding(const Insets& in) { pad_ = in; }
    // 背景卡片：圆角 + surface.overlay 填充 + 可选 1px 描边
    void SetCard(bool on, float radius = 8.f) { card_ = on; radius_ = radius; }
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

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;

    // 遮蔽基类：往里加的子控件自动继承本容器的主题。
    // 这个容器是"当场拼装界面"用的，子控件多半是刚 new 出来的，没人替它挂主题。
    void AddChild(Control* c) {
        if (c && !c->GetTheme()) c->AttachTheme(GetTheme());
        Control::AddChild(c);
    }

    Rect DamageBounds(const Renderer& renderer) const override;
    // 子控件的动画（复选框打勾、嵌套滚动容器追平滑位置）得有人推
    bool Tick(float dt) override;

    bool Interactive() const override { return true; }
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerLeave() override;
    bool OnWheel(const Point& p, float delta) override;

private:
    Size ChildMeasure(Control* c, const Size& available, Renderer* renderer);

    Orientation orient_ = Orientation::Vertical;
    float gap_ = 8.f;
    Insets pad_{};
    bool card_ = false;
    float radius_ = 8.f;
    Color cardColor_;
    Color strokeColor_;
    // 最近一次 Measure 得到的内容高度（Arrange 用它撑开子控件）
    float contentH_ = 0.f;
    float contentW_ = 0.f;
    // 上一次 Measure 的每项期望尺寸：Arrange 不再重新量（没有 Renderer 时量字不准）
    std::unordered_map<Control*, Size> desired_;
    // 被钉死主轴尺寸的子控件
    std::unordered_map<Control*, float> fixedMain_;
    // 交叉轴居中的子控件
    std::unordered_set<Control*> crossCenter_;
    // 深层命中：指针当前在哪个子控件上 / 按下的是谁
    Control* hoverChild_ = nullptr;
    Control* pressedChild_ = nullptr;
};

} // namespace xgui
