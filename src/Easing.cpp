// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Easing.h"

#include "xgui/Types.h"

#include <cmath>

namespace xgui {

namespace {

// 三次贝塞尔在参数 t 处的一个分量：P0=0, P1=p1, P2=p2, P3=1
float Sample(float t, float p1, float p2) {
    float s = 1.f - t;
    return 3.f * s * s * t * p1 + 3.f * s * t * t * p2 + t * t * t;
}

float SampleDeriv(float t, float p1, float p2) {
    float s = 1.f - t;
    return 3.f * s * s * p1 + 6.f * s * t * (p2 - p1) + 3.f * t * t * (1.f - p2);
}

} // namespace

float CubicBezier::Eval(float x) const {
    if (x <= 0.f) return 0.f;
    if (x >= 1.f) return 1.f;
    if (IsLinear()) return x;

    // 先牛顿，收敛快；再二分兜底，防止导数趋 0 时跑飞
    float t = x;
    for (int i = 0; i < 4; ++i) {
        float dx = Sample(t, x1, x2) - x;
        if (std::abs(dx) < 1e-5f) return Sample(t, y1, y2);
        float d = SampleDeriv(t, x1, x2);
        if (std::abs(d) < 1e-6f) break;
        float nt = t - dx / d;
        if (nt < 0.f || nt > 1.f) break;
        t = nt;
    }

    float lo = 0.f, hi = 1.f;
    for (int i = 0; i < 10; ++i) {
        float xt = Sample(t, x1, x2);
        if (std::abs(xt - x) < 1e-5f) break;
        if (xt > x) hi = t;
        else lo = t;
        t = (lo + hi) * 0.5f;
    }
    return Sample(t, y1, y2);
}

} // namespace xgui
