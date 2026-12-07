// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 左导航（NavigationView 的窄版）：竖排条目 + 选中竖条 + 悬停底色。
// 只负责"哪一项被点了"，切页由宿主做。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class Nav : public Control {
public:
    Nav();

    void AddItem(std::wstring text, uint32_t glyph = 0);
    void Clear() { items_.clear(); selected_ = 0; }
    int Count() const { return (int)items_.size(); }
    void SetSelected(int i);
    int Selected() const { return selected_; }
    void SetOnSelect(std::function<void(int)> cb) { onSelect_ = std::move(cb); }

    bool Interactive() const override { return true; }
    int CursorKind() const override { return Disabled() ? 0 : 1; }
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnActivate() override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    int IndexAt(const Point& p) const;

    struct Item {
        std::wstring text;
        uint32_t glyph = 0;
    };
    std::vector<Item> items_;
    int selected_ = 0;
    int hot_ = -1;
    int pressed_ = -1;
    std::function<void(int)> onSelect_;

    TextSpec spec_;
    Color bg_, itemHover_, itemSelected_, itemText_, itemTextSel_, accent_, barColor_;
    Color disabledColor_, focusRing_;
    float padX_ = 8.f, padY_ = 8.f, itemH_ = 36.f, radius_ = 4.f, barW_ = 3.f, iconSize_ = 16.f;
    float gap_ = 10.f;
    std::wstring iconFile_;
};

} // namespace xgui
