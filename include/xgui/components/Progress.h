// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// ProgressRing / ProgressBar。两者都是"进度"语义，但形态完全不同：
// 环走圆头弧（不确定态靠旋转 + 弧长摆动），条走矩形块（不确定态靠块来回扫）。

#pragma once

#include "xgui/Control.h"

namespace xgui {

class ProgressRing : public Control {
public:
    ProgressRing();

    // 直径决定描边与整体尺度，跟 Fluent 的三档一致
    void SetSize(float px);
    float SizePx() const { return size_; }

    void SetIndeterminate(bool on);
    bool Indeterminate() const { return indeterminate_; }
    // 0..1。设了值就自动切成确定态（除非显式 SetIndeterminate(true)）
    void SetValue(float v);
    float Value() const { return value_; }

    void SetColor(const Color& c) { color_ = c; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    bool Tick(float dt) override;
    void OnStyleChanged() override;

private:
    float size_ = 32.f;
    float stroke_ = 3.f;
    bool indeterminate_ = true;
    float value_ = 0.f;      // 目标值
    float shown_ = 0.f;      // 过渡中的值
    float angle_ = 0.f;      // 整体旋转角
    float phase_ = 0.f;      // 弧长摆动相位（0..1）
    Color color_, track_;
};

class ProgressBar : public Control {
public:
    enum class BarState { Normal, Indeterminate, Paused, Error };

    ProgressBar();

    void SetState(BarState s);
    BarState State() const { return barState_; }
    void SetValue(float v);                  // 0..1
    float Value() const { return value_; }
    void SetHeight(float px) { barH_ = px; }
    void SetShowError(bool on) { barState_ = on ? BarState::Error : BarState::Normal; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    bool Tick(float dt) override;
    void OnStyleChanged() override;

private:
    BarState barState_ = BarState::Normal;
    float value_ = 0.f;
    float shown_ = 0.f;
    float barH_ = 3.f;
    float phase_ = 0.f;      // 不确定态扫动相位
    Color color_, track_, errorColor_;
    float radius_ = 1.5f;
};

} // namespace xgui
