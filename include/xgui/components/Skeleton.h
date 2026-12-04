// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Skeleton：占位骨架块。呼吸（shimmer）用亮度脉动近似，不需要渐变笔刷。

#pragma once

#include "xgui/Control.h"

namespace xgui {

class Skeleton : public Control {
public:
    Skeleton();

    void SetShimmer(bool on) { shimmer_ = on; }
    bool Shimmer() const { return shimmer_; }
    void SetHeight(float h) { fixedH_ = h; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    bool Tick(float dt) override;      // 呼吸时返回 true，宿主据此重绘
    void OnStyleChanged() override;

private:
    bool shimmer_ = true;
    float phase_ = 0.f;
    float fixedH_ = 16.f;
    float radius_ = 4.f;
    Color bg_;
    float minAlpha_ = 0.35f;
    float maxAlpha_ = 0.85f;
    float speed_ = 1.1f;
};

} // namespace xgui
