// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Badge：小圆点或计数徽标。内容为空即退化成圆点。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <string>

namespace xgui {

class Badge : public Control {
public:
    Badge();

    void SetContent(std::wstring c) { content_ = std::move(c); dot_ = content_.empty(); }
    const std::wstring& Content() const { return content_; }
    void SetDot(bool dot) { dot_ = dot; if (dot) content_.clear(); }
    bool IsDot() const { return dot_; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    std::wstring content_;
    bool dot_ = true;
    TextSpec spec_;
    float radius_ = 999.f;
    float minH_ = 16.f;
    float padH_ = 5.f;
    float dotSize_ = 8.f;
    Color bg_, fg_;
};

} // namespace xgui
