// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Spinner.h"

#include <cmath>

namespace xgui {

Spinner::Spinner() : Control("spinner") {}

void Spinner::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    color_ = s.ColorOf("color", Color::Hex(0xFF0F6CBD));
    track_ = s.ColorOf("track", Color(0.f, 0.f, 0.f, 0.f));
    size_ = s.Number("size", size_);
    stroke_ = s.Number("stroke", stroke_);
    speed_ = s.Number("speed", speed_);
    sweep_ = s.Number("sweep", sweep_);
}

Size Spinner::Measure(const Size& available, Renderer* r) {
    (void)r;
    float box = (std::min)(size_, (std::min)(available.w, available.h));
    return Size{ box, box };
}

bool Spinner::Tick(float dt) {
    angle_ += speed_ * dt;
    if (angle_ >= 360.f) angle_ = std::fmod(angle_, 360.f);
    return true;
}

void Spinner::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)renderer; (void)style;
    if (rect_.Empty()) return;

    Point c(rect_.CX(), rect_.CY());
    float r = (std::min)(rect_.w, rect_.h) * 0.5f - stroke_ * 0.5f;
    if (r <= 0.f) return;

    // 一条真正的贝塞尔弧（渲染器里走路径几何 + 圆头），不再是 56 段折线
    if (track_.a > 0.f) dl.Arc(c, r, 0.f, 359.9f, stroke_, track_);
    dl.Arc(c, r, angle_, sweep_, stroke_, color_);
}

} // namespace xgui
