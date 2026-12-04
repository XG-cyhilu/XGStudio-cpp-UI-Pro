// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Spinner.h"

#include <cmath>

namespace xgui {

namespace {
constexpr float kPi = 3.14159265358979f;
constexpr int kSegments = 56;

void Arc(DrawList& dl, Point c, float r, float fromDeg, float toDeg, float width, const Color& col) {
    float from = fromDeg * kPi / 180.f;
    float to = toDeg * kPi / 180.f;
    Point prev(c.x + r * std::cos(from), c.y + r * std::sin(from));
    for (int i = 1; i <= kSegments; ++i) {
        float a = from + (to - from) * ((float)i / (float)kSegments);
        Point p(c.x + r * std::cos(a), c.y + r * std::sin(a));
        dl.Line(prev, p, width, col);
        prev = p;
    }
}
} // namespace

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

    if (track_.a > 0.f) Arc(dl, c, r, angle_, angle_ + 360.f, stroke_, track_);
    Arc(dl, c, r, angle_, angle_ + sweep_, stroke_, color_);
}

} // namespace xgui
