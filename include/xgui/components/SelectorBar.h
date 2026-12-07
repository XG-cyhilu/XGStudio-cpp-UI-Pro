// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 选择条：一排并列选项，选中项底下有一块会滑过去的胶囊。
//
// WinUI 的 SelectorBar 就是这个观感：底色不是逐个切换，而是**一块**跟着选中项
// 平移 + 变形（宽度也跟着变），所以切到宽带文字时能看出"长过去"的过程。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class SelectorBar : public Control {
public:
    SelectorBar();

    void AddItem(const std::wstring& text);
    void SetItems(std::vector<std::wstring> items);
    int ItemCount() const { return (int)items_.size(); }

    void SetSelected(int i);
    int Selected() const { return selected_; }
    void SetOnSelect(std::function<void(int)> f) { onSelect_ = std::move(f); }

    void SetItemHeight(float h) {
        itemH_ = h;
        Invalidate();
    }
    // 等宽：每项都按最宽的那项铺开（WinUI 的 EqualWidth）
    void SetEqualWidth(bool on) {
        equal_ = on;
        Invalidate();
    }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    bool Tick(float dt) override;
    void OnStyleChanged() override;

    // 读数：第 i 项落在哪、胶囊现在到哪了
    Rect ItemRect(int i) const {
        return (i >= 0 && i < (int)itemRect_.size()) ? itemRect_[(size_t)i] : Rect();
    }
    Rect PillRect() const { return Rect(pillX_, rect_.y + (rect_.h - 28.f) * 0.5f, pillW_, 28.f); }

    bool Interactive() const override { return true; }
    int CursorKind() const override { return (!Disabled() && hover_ >= 0) ? 1 : 0; }
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerLeave() override;

private:
    void Layout();

    std::vector<std::wstring> items_;
    std::vector<float> itemW_;
    std::vector<Rect> itemRect_;

    int selected_ = 0;
    int hover_ = -1;
    int pressed_ = -1;

    // 胶囊的位置是"会动的"：目标值跟着选中项走，实际值每帧追
    float pillX_ = 0.f;
    float pillW_ = 0.f;
    bool pillInit_ = false;

    float itemH_ = 36.f;
    float padH_ = 12.f;
    float gap_ = 2.f;
    float radius_ = 6.f;

    TextSpec spec_;
    Color textColor_;
    Color textOnColor_;    // 选中项文字（Fluent 用 accent 色）
    Color pillColor_;
    Color hoverColor_;
    Color lineColor_;
    Color disabledColor_;
    Color focusRing_;

    bool equal_ = false;
    std::function<void(int)> onSelect_;
};

} // namespace xgui
