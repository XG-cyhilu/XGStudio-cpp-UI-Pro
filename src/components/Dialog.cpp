// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Dialog.h"

#include "xgui/Shapes.h"

#include "Support.h"

#include <algorithm>

namespace xgui {

Dialog::Dialog() : Popup("dialog") {
    SetModal(true);
    SetDismissOnOutside(false);   // 模态框点外面不关，得显式选
    SetDismissOnEsc(true);
    A11y().role = "dialog";
    A11y().modal = true;
    TabIndex = -1;
    shadowAlpha_ = 0.16f;
    shadowSpread_ = 18.f;
    shadowOffset_ = 6.f;
    titleSpec_.lineHeight = 26.f;
    textSpec_.lineHeight = 20.f;
    btnSpec_.lineHeight = 20.f;
}

void Dialog::SetButtons(bool primary, bool close) {
    hasPrimary_ = primary;
    hasClose_ = close;
}

void Dialog::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    cardBg_ = s.ColorOf("dialog.bg", Color::Hex(0xFFFFFFFF));
    cardStroke_ = s.ColorOf("popup.stroke", Color::Hex(0x14000000));
    titleFg_ = s.ColorOf("dialog.title.fg", Color::Hex(0xFF1B1B1B));
    textFg_ = s.ColorOf("dialog.text.fg", Color::Hex(0xFF424242));
    scrim_ = s.ColorOf("dialog.scrim", Color::Hex(0x4D000000));
    primaryBg_ = s.ColorOf("dialog.primary.bg", Color::Hex(0xFF0F6CBD));
    primaryBgHover_ = s.ColorOf("dialog.primary.bg.hover", Color::Hex(0xFF115EA3));
    primaryFg_ = s.ColorOf("dialog.primary.fg", Color::Hex(0xFFFFFFFF));
    closeBg_ = s.ColorOf("dialog.close.bg", Color::Hex(0xFFFFFFFF));
    closeBgHover_ = s.ColorOf("dialog.close.bg.hover", Color::Hex(0xFFF5F5F5));
    closeFg_ = s.ColorOf("dialog.close.fg", Color::Hex(0xFF1B1B1B));
    closeStroke_ = s.ColorOf("dialog.close.stroke", Color::Hex(0xFFD6D6D6));
    radius_ = s.Number("dialog.radius", radius_);
    pad_ = s.Number("dialog.padding", pad_);
    btnH_ = s.Number("dialog.button.height", btnH_);
    btnRadius_ = s.Number("button.radius", btnRadius_);
    titleSpec_.family = s.TextOf("font.family", titleSpec_.family.c_str());
    titleSpec_.size = s.Number("dialog.title.size", 18.f);
    titleSpec_.weight = 600;
    textSpec_.family = titleSpec_.family;
    textSpec_.size = s.Number("dialog.text.size", 13.f);
    btnSpec_.family = titleSpec_.family;
    btnSpec_.size = s.Number("button.font.size", 14.f);
}

Size Dialog::MeasurePopup(Renderer* r, const Rect& client) {
    float innerW = cardW_ - pad_ * 2.f;
    float h = pad_ * 2.f + titleSpec_.lineHeight;

    if (!title_.empty() && !text_.empty()) h += 8.f;
    if (!text_.empty()) {
        if (r) {
            uint32_t th = r->AddText(text_, textSpec_, innerW);
            h += r->TextBounds(th).h;
        } else {
            h += textSpec_.lineHeight * 2.f;
        }
    }
    if (hasPrimary_ || hasClose_) h += 20.f + btnH_;
    return Size{ (std::min)(cardW_, client.w - 48.f), h };
}

Rect Dialog::PrimaryRect() const {
    if (!hasPrimary_) return Rect();
    float w = 24.f + primaryText_.size() * 14.f * 0.62f;
    w = (std::max)(w, 88.f);
    float right = rect_.R() - pad_;
    return Rect(right - w, rect_.B() - pad_ - btnH_, w, btnH_);
}

Rect Dialog::CloseRect() const {
    if (!hasClose_) return Rect();
    float w = (std::max)(88.f, 24.f + closeText_.size() * 14.f * 0.62f);
    float right = rect_.R() - pad_;
    if (hasPrimary_) right = PrimaryRect().x - 8.f;
    return Rect(right - w, rect_.B() - pad_ - btnH_, w, btnH_);
}

void Dialog::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    PaintCard(dl, rect_, radius_, cardBg_, cardStroke_);

    float x = rect_.x + pad_;
    float y = rect_.y + pad_;
    float innerW = rect_.w - pad_ * 2.f;

    if (!title_.empty()) {
        uint32_t th = renderer.AddText(title_, titleSpec_, innerW);
        Rect tb = renderer.TextBounds(th);
        dl.Text(th, Rect(x, y, tb.w + 1.f, tb.h), titleFg_);
        y += titleSpec_.lineHeight + (text_.empty() ? 0.f : 8.f);
    }
    if (!text_.empty()) {
        uint32_t th = renderer.AddText(text_, textSpec_, innerW);
        Rect tb = renderer.TextBounds(th);
        dl.Text(th, Rect(x, y, tb.w + 1.f, tb.h), textFg_);
    }

    Rect pr = PrimaryRect();
    if (!pr.Empty()) {
        dl.FillRound(pr, btnRadius_, hotPrimary_ ? primaryBgHover_ : primaryBg_);
        uint32_t h = renderer.AddText(primaryText_, btnSpec_, pr.w);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(pr.x + (pr.w - b.w) * 0.5f, pr.y + (pr.h - b.h) * 0.5f, b.w + 1.f, b.h),
                primaryFg_);
    }
    Rect cr = CloseRect();
    if (!cr.Empty()) {
        dl.FillRound(cr, btnRadius_, hotClose_ ? closeBgHover_ : closeBg_);
        dl.StrokeRound(cr.Inflate(-0.5f), btnRadius_, 1.f, closeStroke_);
        uint32_t h = renderer.AddText(closeText_, btnSpec_, cr.w);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(cr.x + (cr.w - b.w) * 0.5f, cr.y + (cr.h - b.h) * 0.5f, b.w + 1.f, b.h),
                closeFg_);
    }
}

void Dialog::OnPointerDown(const Point& p) {
    pressed_ = 0;
    if (PrimaryRect().Contains(p)) pressed_ = 1;
    else if (CloseRect().Contains(p)) pressed_ = 2;
}

void Dialog::OnPointerUp(const Point& p) {
    int was = pressed_;
    pressed_ = 0;
    if (was == 1 && PrimaryRect().Contains(p)) {
        auto cb = onPrimary_;
        Close();
        if (cb) cb();
    } else if (was == 2 && CloseRect().Contains(p)) {
        auto cb = onClose_;
        Close();
        if (cb) cb();
    }
}

void Dialog::OnPointerMove(const Point& p) {
    bool hp = PrimaryRect().Contains(p);
    bool hc = CloseRect().Contains(p);
    if (hp != hotPrimary_ || hc != hotClose_) {
        hotPrimary_ = hp;
        hotClose_ = hc;
        Invalidate();
    }
}

bool Dialog::PopupKey(int vk) {
    if (vk == 0x0D) {   // Enter = 主操作
        if (hasPrimary_) {
            auto cb = onPrimary_;
            Close();
            if (cb) cb();
        }
        return true;
    }
    if (vk == 0x1B) {
        auto cb = onClose_;
        Close();
        if (cb) cb();
        return true;
    }
    return false;
}

} // namespace xgui
