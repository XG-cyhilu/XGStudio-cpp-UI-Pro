// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 通用浮层容器：Flyout / Popover。卡片由基类画，里面塞一个内容控件，
// 内容自己量高，宽度按内容或固定值。
// 注意：本批不做焦点陷阱，要模态的用 Dialog。

#pragma once

#include "xgui/Popup.h"
#include "xgui/Renderer.h"

#include <memory>

namespace xgui {

class Popover : public Popup {
public:
    Popover();

    // 内容控件由 Popover 持有（内部 unique_ptr），外部只拿指针改内容
    Control* SetContent(std::unique_ptr<Control> content);
    Control* Content() const { return content_.get(); }

    void SetPadding(float p) { pad_ = p; }
    void SetCardWidth(float w) { fixedW_ = w; }   // 0 表示跟内容走
    void SetRadius(float r) { radiusOverride_ = r; }

    Size MeasurePopup(Renderer* r, const Rect& client) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;

private:
    std::unique_ptr<Control> content_;
    float pad_ = 16.f;
    float fixedW_ = 0.f;
    float radiusOverride_ = 0.f;
    Color cardBg_, cardStroke_;
    float radius_ = 8.f;
};

} // namespace xgui
