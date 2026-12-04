// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Skeleton.h"

#include <cmath>

namespace xgui {

Skeleton::Skeleton() : Control("skeleton") {}

void Skeleton::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("bg", Color::Hex(0xFFE6E6E6));
    radius_ = s.Number("radius", radius_);
    fixedH_ = s.Number("height", fixedH_);
    minAlpha_ = s.Number("minAlpha", minAlpha_);
    maxAlpha_ = s.Number("maxAlpha", maxAlpha_);
    speed_ = s.Number("speed", speed_);
}

Size Skeleton::Measure(const Size& available, Renderer* r) {
    (void)r;
    return Size{ available.w, (std::min)(fixedH_, available.h) };
}

bool Skeleton::Tick(float dt) {
    if (!shimmer_) return false;
    phase_ += dt * speed_;
    // 相位换算成 0..1 的循环，避免长时间累加丢精度
    if (phase_ > 1024.f) phase_ -= 1024.f;
    return true;
}

void Skeleton::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)renderer; (void)style;
    if (rect_.Empty()) return;

    float a = 1.f;
    if (shimmer_) {
        float t = (std::sin(phase_ * 6.2831853f) + 1.f) * 0.5f;
        a = minAlpha_ + (maxAlpha_ - minAlpha_) * t;
    }
    dl.FillRound(rect_, (std::min)(radius_, rect_.h * 0.5f), bg_.WithAlpha(a));
}

} // namespace xgui
