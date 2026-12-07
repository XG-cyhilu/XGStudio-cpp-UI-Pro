// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// MenuBar：窗口顶上一排"菜单名字"，点开是 Menu。
//
// 它不管菜单里有什么——`AddItem` 收一个 fill 回调，打开时把条目塞进 Menu。
// 打开期间指针横向移到另一项，菜单直接换过去（Fluent 菜单栏就是这个手感，
// 切换不播退场动画）。
//
// 键盘只做 Esc 收起（由 Popup 自己吞），Alt 激活留给宿主决定。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace xgui {

class Menu;

class MenuBar : public Control {
public:
    MenuBar();
    ~MenuBar() override;

    // fill 每次打开时调一次：往里 AddItem / SetOnPick 都行
    void AddItem(std::wstring text, std::function<void(Menu&)> fill);
    void ClearItems();

    int ItemCount() const { return (int)items_.size(); }
    // 第 i 项在控件坐标里的矩形
    Rect ItemRect(int i) const;
    // 当前展开的是第几项（-1 没开）
    int OpenIndex() const { return open_; }

    // 直接展开某一项（Alt 激活、自检用）
    void OpenItem(int i);
    void CloseMenu();

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    Rect DamageBounds(const Renderer& renderer) const override;

    bool Interactive() const override { return !Disabled(); }
    int CursorKind() const override { return Disabled() ? 0 : 2; }
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerLeave() override;
    void OnActivate() override;

private:
    struct Item {
        std::wstring text;
        std::function<void(Menu&)> fill;
        Rect r;
        float textW = 0.f;
    };

    void LayoutItems();
    int IndexAt(const Point& p) const;

    std::vector<Item> items_;
    std::unique_ptr<Menu> menu_;
    int open_ = -1;
    int hot_ = -1;
    int pressed_ = -1;

    TextSpec spec_;
    Color fg_, fgOpen_, hoverBg_, pressBg_, openBg_;
    float padX_ = 12.f;
    float gap_ = 2.f;
    float h_ = 32.f;
};

} // namespace xgui
