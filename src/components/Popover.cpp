// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Popover.h"

#include "xgui/Shapes.h"

#include <algorithm>

namespace xgui {

Popover::Popover() : Popup("popover") {
    SetModal(false);
    SetDismissOnOutside(true);
    A11y().role = "group";
    TabIndex = -1;
}

Control* Popover::SetContent(std::unique_ptr<Control> content) {
    content_ = std::move(content);
    if (content_) content_->AttachTheme(GetTheme());
    Invalidate();
    return content_.get();
}

void Popover::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    cardBg_ = s.ColorOf("popover.bg", s.ColorOf("popup.bg", Color::Hex(0xFFFFFFFF)));
    cardStroke_ = s.ColorOf("popup.stroke", Color::Hex(0x14000000));
    radius_ = s.Number("popover.radius", s.Number("popup.radius", 8.f));
    if (radiusOverride_ > 0.f) radius_ = radiusOverride_;
}

Size Popover::MeasurePopup(Renderer* r, const Rect& client) {
    float w = fixedW_;
    float h = pad_ * 2.f;
    if (content_) {
        Size want = content_->Measure(Size{ (std::max)(120.f, client.w * 0.5f), client.h }, r);
        if (w <= 0.f) w = want.w + pad_ * 2.f;
        h += want.h;
    } else {
        if (w <= 0.f) w = 200.f;
    }
    w = (std::min)(w, client.w - 16.f);
    h = (std::min)(h, client.h - 16.f);
    return Size{ w, h };
}

void Popover::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    PaintCard(dl, rect_, radius_, cardBg_, cardStroke_);

    if (content_) {
        Rect inner(rect_.x + pad_, rect_.y + pad_, rect_.w - pad_ * 2.f, rect_.h - pad_ * 2.f);
        content_->Arrange(inner);
        dl.PushClip(rect_);
        content_->Paint(renderer, dl, content_->Style());
        dl.PopClip();
    }
}

void Popover::OnPointerDown(const Point& p) {
    if (content_ && content_->Interactive() && content_->HitBounds().Contains(p)) {
        content_->OnPointerDown(p);
    }
}

void Popover::OnPointerUp(const Point& p) {
    if (content_ && content_->HitBounds().Contains(p)) {
        content_->OnPointerUp(p);
        if (content_->Interactive()) content_->OnActivate();
    }
}

void Popover::OnPointerMove(const Point& p) {
    if (!content_) return;
    bool in = content_->HitBounds().Contains(p);
    if (content_->HasState(ControlState::Hovered) != in) {
        content_->SetStateBit(ControlState::Hovered, in);
        Invalidate();
    }
    if (in) content_->OnPointerMove(p);
}

} // namespace xgui
