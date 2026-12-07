// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 面包屑：一串路径项，中间用 chevron 分隔，最后一项是"当前所在"，不可点。
//
// 宽度不够时从中间折叠：留下第一项和最后一项，中间变成一个省略号
// （WinUI 是把被折叠的那几项塞进一个 flyout，这里先只做"…"标记）。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class BreadcrumbBar : public Control {
public:
    BreadcrumbBar();

    void SetItems(std::vector<std::wstring> items);
    const std::vector<std::wstring>& Items() const { return items_; }
    void AddItem(const std::wstring& t);
    void Clear();

    // 点了第 index 项（末项不触发）
    void SetOnItemClick(std::function<void(int)> f) { onClick_ = std::move(f); }
    void SetItemHeight(float h) {
        itemH_ = h;
        Invalidate();
    }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    // 读数：折没折叠、实际摆出来几项、第 k 个可见项是谁 / 在哪
    bool Folded() const { return folded_; }
    size_t VisibleCount() const { return itemRect_.size(); }
    int VisibleIndexAt(size_t k) const { return k < itemIndex_.size() ? itemIndex_[k] : -1; }
    Rect VisibleRectAt(size_t k) const { return k < itemRect_.size() ? itemRect_[k] : Rect(); }
    float TotalWidth() const { return totalW_; }

    bool Interactive() const override { return true; }
    int CursorKind() const override { return (!Disabled() && hover_ >= 0) ? 1 : 0; }
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerLeave() override;

private:
    void Layout(float x, float availW);

    std::vector<std::wstring> items_;
    std::vector<float> itemW_;       // 每项的实际占位宽（文本 + 左右 padding）
    std::vector<Rect> itemRect_;
    std::vector<int> itemIndex_;     // itemRect_ 对应的原始下标
    Rect dotsRect_;
    float totalW_ = 0.f;
    bool folded_ = false;
    int headCount_ = 0;   // 折叠时前面放了几项（0 或 1），画省略号分隔符要看它

    float itemH_ = 32.f;
    float padH_ = 8.f;
    float gap_ = 4.f;
    float dotsW_ = 22.f;

    TextSpec itemSpec_;
    TextSpec lastSpec_;
    TextSpec sepSpec_;

    Color textColor_;
    Color dimColor_;
    Color hoverColor_;
    Color sepColor_;
    Color disabledColor_;
    Color focusRing_;

    int hover_ = -1;
    int pressed_ = -1;
    std::function<void(int)> onClick_;
};

} // namespace xgui
