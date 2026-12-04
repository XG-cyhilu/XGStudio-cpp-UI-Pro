// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Badge.h"

#include "xgui/Renderer.h"
#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

Badge::Badge() : Control("badge") {
    spec_.size = 11.f;
    spec_.weight = 600;
    spec_.align = 1;
}

void Badge::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("bg", Color::Hex(0xFF0F6CBD));
    fg_ = s.ColorOf("fg", Color::Hex(0xFFFFFFFF));
    radius_ = s.Number("radius", radius_);
    minH_ = s.Number("minHeight", minH_);
    padH_ = s.Number("paddingH", padH_);
    dotSize_ = s.Number("dotSize", dotSize_);
    spec_.size = s.Number("font.size", spec_.size);
    spec_.weight = (int)s.Number("font.weight", (float)spec_.weight);
}

Size Badge::Measure(const Size& available, Renderer* r) {
    if (dot_) return Size{ dotSize_, dotSize_ };
    Size out{ dotSize_, minH_ };
    if (!r) return out;
    uint32_t h = r->AddText(content_, spec_, 1e5f);
    Rect b = r->TextBounds(h);
    out.w = (std::max)(dotSize_, b.w + padH_ * 2.f);
    out.h = (std::max)(minH_, b.h);
    out.w = (std::min)(out.w, available.w);
    return out;
}

void Badge::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    // 圆点永远是正圆；计数徽标是窄圆角矩形（不再是胶囊）
    float radius = dot_ ? (std::min)(rect_.w, rect_.h) * 0.5f
                        : EffectiveRadius(radius_, rect_.w, rect_.h);
    dl.FillRound(rect_, radius, bg_);

    if (dot_ || content_.empty()) return;
    uint32_t h = renderer.AddText(content_, spec_, rect_.w);
    Rect b = renderer.TextBounds(h);
    dl.Text(h, Rect(rect_.x, detail::CenterY(rect_, b.h), rect_.w, b.h), fg_);
}

} // namespace xgui
