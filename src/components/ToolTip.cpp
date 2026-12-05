// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/ToolTip.h"

#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

ToolTip::ToolTip() : Popup("tooltip") {
    SetModal(false);
    SetDismissOnOutside(false);   // 提示不吃点击，鼠标一动就自己收
    SetDismissOnEsc(false);
    A11y().role = "tooltip";
    TabIndex = -1;
    SetGap(4.f);
    SetCenterOnAnchor(true);   // 提示框以控件中线对齐，而不是左边缘对齐
    shadowAlpha_ = 0.10f;
    shadowSpread_ = 8.f;
    shadowOffset_ = 8.f;
    spec_.lineHeight = 16.f;
}

void ToolTip::SetText(std::wstring t) {
    if (text_ == t) return;
    text_ = std::move(t);
    Invalidate();
}

void ToolTip::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("tooltip.bg", Color::Hex(0xFFFFFFFF));
    fg_ = s.ColorOf("tooltip.fg", Color::Hex(0xFF1B1B1B));
    stroke_ = s.ColorOf("tooltip.stroke", Color::Hex(0xFFE0E0E0));
    radius_ = s.Number("tooltip.radius", radius_);
    padX_ = s.Number("tooltip.paddingH", padX_);
    padY_ = s.Number("tooltip.paddingV", padY_);
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    spec_.size = s.Number("tooltip.font.size", 12.f);
    spec_.lineHeight = s.Number("tooltip.font.line", 16.f);
}

Size ToolTip::MeasurePopup(Renderer* r, const Rect& client) {
    float w = 80.f;
    float h = spec_.size + padY_ * 2.f;
    if (r && !text_.empty()) {
        uint32_t handle = r->AddText(text_, spec_, client.w * 0.4f);
        Rect b = r->TextBounds(handle);
        w = b.w + padX_ * 2.f;
        h = b.h + padY_ * 2.f;
    }
    return Size{ (std::min)(w, client.w - 16.f), h };
}

void ToolTip::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;
    PaintCard(dl, rect_, radius_, bg_, stroke_);
    if (text_.empty()) return;
    uint32_t th = renderer.AddText(text_, spec_, rect_.w - padX_ * 2.f);
    Rect tb = renderer.TextBounds(th);
    dl.PushClip(rect_);
    dl.Text(th, Rect(rect_.x + padX_, detail::CenterY(rect_, tb.h), tb.w + 1.f, tb.h), fg_);
    dl.PopClip();
}

} // namespace xgui
