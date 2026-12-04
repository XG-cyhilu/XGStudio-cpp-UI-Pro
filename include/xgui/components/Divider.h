// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Divider：一条线。粗细/颜色/缩进都是 token。

#pragma once

#include "xgui/Control.h"

namespace xgui {

enum class Orientation { Horizontal, Vertical };

class Divider : public Control {
public:
    Divider();

    void SetOrientation(Orientation o) { orientation_ = o; }
    Orientation GetOrientation() const { return orientation_; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    Orientation orientation_ = Orientation::Horizontal;
    float thickness_ = 1.f;
    float inset_ = 0.f;
    Color color_;
};

} // namespace xgui
