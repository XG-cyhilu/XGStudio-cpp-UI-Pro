// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Progress.h"

#include "xgui/Shapes.h"

#include <cmath>

namespace xgui {

namespace {
constexpr float kPi = 3.14159265358979f;

float Clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
} // namespace

// ---------------------------------------------------------------- ProgressRing

ProgressRing::ProgressRing() : Control("progressring") {}

void ProgressRing::SetSize(float px) {
    size_ = (std::max)(8.f, px);
    // 描边跟直径走：Fluent 里 16→2、32→3、64→4，线性插值取整
    stroke_ = Clampf(size_ * 0.09375f, 2.f, 4.f);
}

void ProgressRing::SetIndeterminate(bool on) {
    indeterminate_ = on;
    Invalidate();
}

void ProgressRing::SetValue(float v) {
    value_ = Clamp01(v);
    if (indeterminate_) indeterminate_ = false;
}

void ProgressRing::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    color_ = s.ColorOf("progressring.color", s.ColorOf("accent", Color::Hex(0xFF0F6CBD)));
    track_ = s.ColorOf("progressring.track", Color::Hex(0x1F000000));
    // 尺寸也可由主题给（画廊里按档位摆放时用得上）
    float tokenSize = s.Number("progressring.size", size_);
    if (tokenSize > 0.f && tokenSize != size_) SetSize(tokenSize);
    stroke_ = s.Number("progressring.stroke", stroke_);
}

Size ProgressRing::Measure(const Size& available, Renderer* r) {
    (void)r;
    float box = (std::min)(size_, (std::min)(available.w, available.h));
    if (box <= 0.f) box = size_;
    return Size{ box, box };
}

bool ProgressRing::Tick(float dt) {
    if (dt <= 0.f) return false;
    bool moved = false;
    if (indeterminate_) {
        // 旋转 + 弧长呼吸，两个频率不同才有"活"的感觉
        angle_ = std::fmod(angle_ + 260.f * dt, 360.f);
        phase_ += dt / 1.4f;
        if (phase_ >= 1.f) phase_ -= std::floor(phase_);
        moved = true;
    }
    // 值过渡：120ms 追上，避免数值跳变时弧"啪"地闪一下
    if (std::fabs(shown_ - value_) > 0.0005f) {
        float k = 1.f - std::pow(0.001f, dt / 0.12f);
        shown_ += (value_ - shown_) * k;
        if (std::fabs(shown_ - value_) <= 0.0005f) shown_ = value_;
        moved = true;
    }
    return moved;
}

void ProgressRing::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    (void)renderer;
    if (rect_.Empty()) return;
    float r = (std::min)(rect_.w, rect_.h) * 0.5f - stroke_ * 0.5f;
    if (r <= 0.f) return;
    const Point c(rect_.CX(), rect_.CY());

    if (track_.a > 0.f) dl.Arc(c, r, 0.f, 359.9f, stroke_, track_);

    if (indeterminate_) {
        // 60°..300° 呼吸；用 (1-cos)/2 让两端自然停一下
        float k = 0.5f - 0.5f * std::cos(phase_ * 2.f * kPi);
        float sweep = 60.f + 240.f * k;
        dl.Arc(c, r, angle_ - 90.f, sweep, stroke_, color_);
        return;
    }

    float sweep = 360.f * Clamp01(shown_);
    if (sweep <= 0.4f) return;   // 太小画出来就是个点，不如不画
    dl.Arc(c, r, -90.f, sweep, stroke_, color_);
}

// ---------------------------------------------------------------- ProgressBar

ProgressBar::ProgressBar() : Control("progressbar") {}

void ProgressBar::SetState(BarState s) {
    barState_ = s;
    Invalidate();
}

void ProgressBar::SetValue(float v) {
    value_ = Clamp01(v);
    if (barState_ == BarState::Indeterminate) barState_ = BarState::Normal;
}

void ProgressBar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    color_ = s.ColorOf("progressbar.color", s.ColorOf("accent", Color::Hex(0xFF0F6CBD)));
    track_ = s.ColorOf("progressbar.track", Color::Hex(0xFFE5E5E5));
    errorColor_ = s.ColorOf("progressbar.error", Color::Hex(0xFFC42B1C));
    barH_ = s.Number("progressbar.height", barH_);
    radius_ = s.Number("progressbar.radius", barH_ * 0.5f);
}

Size ProgressBar::Measure(const Size& available, Renderer* r) {
    (void)r;
    return Size{ available.w, (std::min)(barH_, available.h) };
}

bool ProgressBar::Tick(float dt) {
    if (dt <= 0.f) return false;
    bool moved = false;
    if (barState_ == BarState::Indeterminate) {
        phase_ = std::fmod(phase_ + dt / 1.8f, 1.f);
        moved = true;
    }
    if (std::fabs(shown_ - value_) > 0.0005f) {
        float k = 1.f - std::pow(0.001f, dt / 0.2f);
        shown_ += (value_ - shown_) * k;
        if (std::fabs(shown_ - value_) <= 0.0005f) shown_ = value_;
        moved = true;
    }
    return moved;
}

void ProgressBar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    (void)renderer;
    if (rect_.Empty() || rect_.w <= 0.f) return;
    const float r = (std::min)(radius_, rect_.h * 0.5f);
    const float y = rect_.y + (rect_.h - barH_) * 0.5f;
    const Rect trackRect(rect_.x, y, rect_.w, barH_);

    Color fill = color_;
    if (barState_ == BarState::Error) fill = errorColor_;
    if (barState_ == BarState::Paused) fill = fill.WithAlpha(0.6f);

    if (barState_ == BarState::Indeterminate) {
        if (track_.a > 0.f) dl.FillRound(trackRect, r, track_);
        // 40% 宽度的块，从左侧 -40% 扫到 100%，两端各留一点收尾
        const float w = rect_.w * 0.4f;
        const float x = rect_.x + (rect_.w + w) * phase_ - w;
        Rect bar(x, y, w, barH_);
        // 越界部分裁掉，避免块跑到控件外
        if (bar.x < rect_.x) {
            float cut = rect_.x - bar.x;
            bar.x = rect_.x;
            bar.w -= cut;
        }
        if (bar.R() > rect_.R()) bar.w = rect_.R() - bar.x;
        if (bar.w > 0.f) dl.FillRound(bar, r, fill);
        return;
    }

    if (track_.a > 0.f) dl.FillRound(trackRect, r, track_);
    const float frac = Clamp01(shown_);
    if (frac <= 0.f) return;
    float w = rect_.w * frac;
    // 极短时别退化成一条竖线，至少给一个圆头宽度
    if (w < barH_) w = (std::min)(barH_, rect_.w);
    dl.FillRound(Rect(rect_.x, y, w, barH_), r, fill);
}

} // namespace xgui
