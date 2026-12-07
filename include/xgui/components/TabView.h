// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// TabView：一排标签 + 一块内容区。
//
// 继承 Panel 而不是 Control：内容要能接指针、能跑自己的动画，靠 Panel 那层
// "转发指针 + 递归 Tick" 才不用自己写一遍。未选中的内容会被摆成空矩形，
// Panel::Paint 会跳过空 Bounds，所以它们既不画也不吃点击。
//
// 标签栏溢出时横向滚（滚轮 / 拖），选中项切换后自动滚进可视区。
// 标签可以拖着重排：拖动中只移动自己，松手按落点插进去。

#pragma once

#include "xgui/Panel.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class TabView : public Panel {
public:
    TabView();
    ~TabView() override;

    // 返回新标签下标
    int AddTab(std::wstring header, uint32_t glyph = 0);
    void RemoveTab(int i);
    void ClearTabs();

    int TabCount() const { return (int)tabs_.size(); }
    const std::wstring& Header(int i) const;
    void SetHeader(int i, std::wstring h);
    void SetTabIcon(int i, uint32_t glyph);
    void SetTabClosable(int i, bool on);
    bool TabClosable(int i) const;

    // 内容归 TabView 所有（RemoveTab / ClearTabs / 析构都 delete）
    Control* Content(int i) const;
    void SetContent(int i, Control* c);

    int SelectedIndex() const { return selected_; }
    void SetSelectedIndex(int i);
    void SetOnSelectionChanged(std::function<void(int)> cb) { onSelect_ = std::move(cb); }
    // 点叉时先问一声，宿主可以拦下来（比如"有未保存改动"）
    void SetOnTabCloseRequested(std::function<void(int)> cb) { onClose_ = std::move(cb); }

    void SetAllowAddTab(bool on);
    void SetOnAddTabRequested(std::function<void()> cb) { onAdd_ = std::move(cb); }

    // 标签矩形（自检与命中调试用）
    Rect TabRect(int i) const;
    float TabScrollOffset() const { return xOffset_; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void OnStyleChanged() override;

    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerLeave() override;
    bool OnWheel(const Point& p, float delta) override;

protected:
    Size MeasureCore(const Size& available, Renderer* renderer) override;
    void ArrangeCore(const Rect& inner) override;
    void PaintCore(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;

private:
    struct Tab {
        std::wstring header;
        uint32_t glyph = 0;
        Control* content = nullptr;
        bool closable = true;
        float w = 0.f;
        float x = 0.f;   // 相对标签栏原点的位置（不含滚动偏移）
    };

    void LayoutTabs(float availW);
    void MeasureTabs(Renderer* renderer);
    int TabAt(const Point& p) const;        // 点在哪个标签上（含关闭键）
    int CloseAt(const Point& p) const;      // 点在哪个关闭键上
    bool AddRectAt(const Point& p) const;
    void MoveTab(int from, int to);
    void EnsureVisible(int i);
    void RefreshContents();
    void DropContent(Control* c);

    std::vector<Tab> tabs_;
    int selected_ = -1;
    int hot_ = -1;
    int hotClose_ = -1;
    int pressed_ = -1;
    bool pressedClose_ = false;

    // 拖拽重排
    float dragStartX_ = 0.f;
    int dragFrom_ = -1;
    int dragTo_ = -1;
    bool dragging_ = false;

    float xOffset_ = 0.f;
    float contentW_ = 0.f;

    bool allowAdd_ = true;
    Rect tabsRect_;
    Rect addRect_;

    TextSpec spec_;
    Color fg_, fgSel_, hoverBg_, pressBg_, selBg_, headerBg_, stroke_, sep_, closeFg_, closeHoverBg_, addFg_;
    // 尺寸照 WinUI TabViewItem：标签高 32，标签栏上方留 8，字号 12
    float tabH_ = 32.f;
    float headerPad_ = 8.f;
    float tabPadL_ = 8.f;
    float tabPadR_ = 4.f;
    float closeW_ = 32.f;
    float closeIcon_ = 16.f;
    float iconSize_ = 16.f;
    float addW_ = 32.f;
    float addH_ = 24.f;
    float radius_ = 8.f;

    std::function<void(int)> onSelect_;
    std::function<void(int)> onClose_;
    std::function<void()> onAdd_;
};

} // namespace xgui
