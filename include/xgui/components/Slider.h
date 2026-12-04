// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Slider：轨道 + 圆形拇指。支持拖动、点击定位、左右方向键。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>

namespace xgui {

class Slider : public Control {
public:
    Slider();

    void SetValue(float v01);
    float Value() const { return value_; }
    void SetRange(float minV, float maxV) { min_ = minV; max_ = maxV; }
    float MinValue() const { return min_; }
    float MaxValue() const { return max_; }
    // 显示值：min + (max-min) * value
    float ScaledValue() const { return min_ + (max_ - min_) * value_; }
    void SetOnChange(std::function<void(float)> cb) { onChange_ = std::move(cb); }

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnKeyDown(int vk) override;
    void OnActivate() override {}

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    bool Tick(float dt) override;

private:
    void SetFromX(float x);
    Rect TrackRect() const;

    float value_ = 0.5f;
    float min_ = 0.f, max_ = 100.f;
    std::function<void(float)> onChange_;

    // 拇指位置用弹簧追 value_：点击轨道、按方向键是有回弹的滑过去；
    // 拖动时直接 Jump，一点延迟都不能有（迟滞会被当成"不跟手"）。
    Spring thumbPos_;
    // 已经开始拖了才锁死跟随：单纯点一下轨道时让弹簧把它弹过去更好看
    bool followPointer_ = false;

    Color track_, trackHover_, fill_, fillHover_, fillDisabled_, thumb_, thumbBorder_, thumbHover_;
    float trackH_ = 4.f;
    float thumbR_ = 10.f;
    float minWidth_ = 220.f;
};

} // namespace xgui
