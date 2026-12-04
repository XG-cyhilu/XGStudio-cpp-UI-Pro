// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Spinner：转动的一道弧。用折线拼弧，避免为此引入路径几何缓存。

#pragma once

#include "xgui/Control.h"

namespace xgui {

class Spinner : public Control {
public:
    Spinner();

    void SetSize(float px) { size_ = px; }
    void SetSpeed(float degPerSec) { speed_ = degPerSec; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    bool Tick(float dt) override;
    void OnStyleChanged() override;

private:
    float size_ = 20.f;
    float stroke_ = 2.f;
    float speed_ = 540.f;
    float sweep_ = 270.f;
    float angle_ = 0.f;
    Color color_, track_;
};

} // namespace xgui
