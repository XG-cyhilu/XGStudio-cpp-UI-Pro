// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Panel：容器基类。补的是"父子布局"这一层。
//
// 之前每个容器（StackPanel / ScrollView）自己量、自己摆，谁也不能嵌谁，
// 因为没有统一的"把 Measure/Arrange 递归下去"的地方。Panel 就是这一层：
//
//   Panel          拥有子控件、管主题、转发指针事件、递归 Measure/Arrange/Paint
//   ├ StackPanel   一维排布（垂直/水平 + gap）
//   ├ Grid         行列轨道（Pixel / Auto / Star）+ 跨行跨列
//   ├ WrapPanel    自动换行
//   └ Canvas       绝对定位（Left/Top）
//
// 坐标约定和库里其它地方一致：**子控件的 Bounds 是绝对坐标**，Arrange 时把自己
// 的原点加上去，不引相对坐标。这样 ScrollView 的平移、脏区、命中全都不用改。

#pragma once

#include "xgui/Control.h"

#include <unordered_map>

namespace xgui {

class Panel : public Control {
public:
    explicit Panel(const char* name);
    // 拥有子控件：这个容器是用来"当场组装一段界面"的，子控件没有别的主人。
    ~Panel() override;

    // 加进来就归本容器所有（析构时 delete）。没挂主题的自动继承本容器的。
    // 注意：这和 Control::AddChild 是两套语义 —— 基类那条只登记父子关系，
    // 不管生死；Panel 这条是"收养"。
    void AddChild(Control* c);
    void Add(Control* c) { AddChild(c); }
    // 摘下来但不删（要挪到别处去用它）
    void DetachChild(Control* c);
    // 摘下来并 delete
    void RemoveAndDelete(Control* c);
    void ClearChildren();

    // 主题要往整棵树灌：容器常常是"先组装、后挂主题"，挂的时候子控件
    // （甚至孙子）都已经在了，只挂自己那一层的话里面全是未初始化颜色。
    void AttachTheme(Theme* theme);
    void OnStyleChanged() override;

    void SetPadding(const Insets& in) { pad_ = in; }
    const Insets& Padding() const { return pad_; }
    // 内容区：rect_ 减掉 padding
    Rect InnerRect() const;

    // 卡片底：圆角 + 1px 描边，画在子控件之前。
    // 用 surface.overlay 而不是 surface.card —— card 在演示主题里被钉成白色，
    // 深色模式下会变一块白板。
    void SetCard(bool on, float radius = 8.f) {
        card_ = on;
        cardR_ = radius;
        Invalidate();
    }
    bool Card() const { return card_; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    Rect DamageBounds(const Renderer& renderer) const override;
    bool Tick(float dt) override;

    bool Interactive() const override { return true; }
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerLeave() override;
    bool OnWheel(const Point& p, float delta) override;

    // 指针底下的最内层子控件（一层层往里钻，嵌套面板也对）
    Control* HitChild(const Point& p) const;
    // 某个子控件自己改了期望尺寸（展开动画这类），请父级按新尺寸重排一次。
    // 只丢这一个子控件的缓存，其它兄弟照旧命中，改动会一路往上冒泡。
    void InvalidateChildLayout(Control* c);
    // 当前被悬停/按住的子控件（面板自己维护，宿主用不上，调试用）
    Control* HoverChild() const { return hoverChild_; }
    Control* PressedChild() const { return pressedChild_; }

protected:
    // 子类只实现这两个：给内容区，量出内容尺寸；把内容摆进内容区。
    // padding 由基类负责加减，子类看到的 available / inner 已经是内容区。
    virtual Size MeasureCore(const Size& available, Renderer* renderer) = 0;
    virtual void ArrangeCore(const Rect& inner) = 0;
    // 背景（卡片底、网格线之类）。默认什么都不画，子控件由基类统一画。
    virtual void PaintCore(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
        (void)renderer;
        (void)dl;
        (void)style;
    }

    // 量一个子控件并把结果记进缓存。renderer 为空时（Arrange 阶段）直接用缓存，
    // 否则会把文字重量一遍，宽度还可能因为可用宽不同而变，摆出来的位置跟着抖。
    Size ChildMeasure(Control* c, const Size& available, Renderer* renderer);
    Size DesiredOf(Control* c) const;
    void SetDesired(Control* c, const Size& s) { desired_[c] = s; }
    // 子类改过空间的（Grid 给轨道算宽、Wrap 给行算高），量完顺手存回来
    void ForgetDesired() { desired_.clear(); }

private:
    void AttachDeep(Control* c);

    Insets pad_{};
    bool card_ = false;
    float cardR_ = 8.f;
    std::unordered_map<Control*, Size> desired_;
    Control* hoverChild_ = nullptr;
    Control* pressedChild_ = nullptr;
};

} // namespace xgui
