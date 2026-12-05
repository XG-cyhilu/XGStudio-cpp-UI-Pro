// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 工具提示：深色小卡片，贴在控件下方。由宿主在悬停超时后打开，
// 组件本身只管量字和绘制。

#pragma once

#include "xgui/Popup.h"
#include "xgui/Renderer.h"

#include <string>

namespace xgui {

class ToolTip : public Popup {
public:
    ToolTip();

    void SetText(std::wstring t);
    std::wstring Text() const { return text_; }
    // 0 下 / 1 上 / 2 右 / 3 左，默认下方
    Size MeasurePopup(Renderer* r, const Rect& client) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    std::wstring text_;
    Color bg_, fg_, stroke_;
    float radius_ = 4.f, padX_ = 9.f, padY_ = 5.f;
    TextSpec spec_;
};

} // namespace xgui
