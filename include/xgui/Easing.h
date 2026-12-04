// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 缓动曲线。给的是 CSS 那套 cubic-bezier(x1,y1,x2,y2)，
// 曲线数值取自 Fluent 2 的 motion tokens。

#pragma once

namespace xgui {

struct CubicBezier {
    float x1 = 0.f;
    float y1 = 0.f;
    float x2 = 0.f;
    float y2 = 1.f;

    // 给定时间进度 x（0..1），返回值进度 y（0..1）
    float Eval(float x) const;

    bool IsLinear() const { return x1 == y1 && x2 == y2; }
};

namespace curves {

// 匀速。只该用在旋转、进度这类需要恒定速率的场景
constexpr CubicBezier linear{ 0.f, 0.f, 1.f, 1.f };

// 通用缓动
constexpr CubicBezier easyEase{ 0.33f, 0.f, 0.67f, 1.f };        // 慢-快-慢
constexpr CubicBezier easyEaseMax{ 0.60f, 0.f, 0.20f, 1.f };     // 两端更慢

// 减速：进场、悬停抬升、展开。开头快，收尾稳
constexpr CubicBezier decelerateMin{ 0.20f, 0.f, 0.40f, 1.f };
constexpr CubicBezier decelerateMid{ 0.f, 0.f, 0.f, 1.f };
constexpr CubicBezier decelerateMax{ 0.10f, 0.90f, 0.20f, 1.f };

// 加速：退场、收起、按下后回弹前段
constexpr CubicBezier accelerateMin{ 0.30f, 0.f, 0.80f, 0.15f };
constexpr CubicBezier accelerateMid{ 0.50f, 0.f, 1.f, 1.f };
constexpr CubicBezier accelerateMax{ 0.90f, 0.10f, 1.f, 0.20f };

} // namespace curves
} // namespace xgui
