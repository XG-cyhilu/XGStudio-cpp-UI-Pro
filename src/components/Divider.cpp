// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Divider.h"

namespace xgui {

Divider::Divider() : Control("divider") {}

void Divider::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    color_ = s.ColorOf("color", Color::Hex(0xFFE0E0E0));
    thickness_ = s.Number("thickness", 1.f);
    inset_ = s.Number("inset", 0.f);
}

Size Divider::Measure(const Size& available, Renderer* r) {
    (void)r;
    if (orientation_ == Orientation::Vertical)
        return Size{ thickness_, available.h };
    return Size{ available.w, thickness_ };
}

void Divider::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)renderer; (void)style;
    if (rect_.Empty()) return;

    if (orientation_ == Orientation::Vertical) {
        float h = rect_.h - inset_ * 2.f;
        if (h <= 0.f) return;
        dl.FillRect(Rect(rect_.x + (rect_.w - thickness_) * 0.5f, rect_.y + inset_, thickness_, h),
                    color_);
    } else {
        float w = rect_.w - inset_ * 2.f;
        if (w <= 0.f) return;
        dl.FillRect(Rect(rect_.x + inset_, rect_.y + (rect_.h - thickness_) * 0.5f, w, thickness_),
                    color_);
    }
}

} // namespace xgui
