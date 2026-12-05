// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/MessageBar.h"

#include "xgui/Shapes.h"

#include "Support.h"

#include <algorithm>

namespace xgui {

MessageBar::MessageBar() : Control("messagebar") {
    titleSpec_.lineHeight = 20.f;
    textSpec_.lineHeight = 20.f;
    A11y().role = "status";
    A11y().liveRegion = true;
}

void MessageBar::SetSeverity(BarSeverity s) {
    if (severity_ == s) return;
    severity_ = s;
    Invalidate();
}

void MessageBar::SetAction(std::wstring label, std::function<void()> cb) {
    actionLabel_ = std::move(label);
    onAction_ = std::move(cb);
}

void MessageBar::SetGlyphs(uint32_t info, uint32_t success, uint32_t warning, uint32_t error,
                           uint32_t close) {
    gInfo_ = info;
    gSuccess_ = success;
    gWarning_ = warning;
    gError_ = error;
    gClose_ = close;
}

void MessageBar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    fg_ = s.ColorOf("bar.fg", Color::Hex(0xFF1B1B1B));
    fgSub_ = s.ColorOf("bar.fg.sub", Color::Hex(0xFF4A4A4A));
    closeFg_ = s.ColorOf("bar.close.fg", Color::Hex(0xFF5C5C5C));
    actionFg_ = s.ColorOf("bar.action.fg", Color::Hex(0xFF0F6CBD));
    radius_ = s.Number("bar.radius", radius_);
    padX_ = s.Number("bar.paddingH", padX_);
    padY_ = s.Number("bar.paddingV", padY_);
    iconSize_ = s.Number("bar.icon.size", iconSize_);
    gap_ = s.Number("bar.gap", gap_);
    titleSpec_.family = s.TextOf("font.family", titleSpec_.family.c_str());
    titleSpec_.size = s.Number("bar.title.size", 14.f);
    titleSpec_.weight = 600;
    textSpec_ = titleSpec_;
    textSpec_.weight = 400;
    textSpec_.size = s.Number("bar.text.size", 13.f);
}

void MessageBar::ColorsFor(Color& fill, Color& band) {
    switch (severity_) {
    case BarSeverity::Success:
        fill = Style().ColorOf("bar.success.bg", Color::Hex(0xFFF0FAF1));
        band = Style().ColorOf("bar.success.accent", Color::Hex(0xFF0E7A0D));
        break;
    case BarSeverity::Warning:
        fill = Style().ColorOf("bar.warning.bg", Color::Hex(0xFFFFF8ED));
        band = Style().ColorOf("bar.warning.accent", Color::Hex(0xFFB86000));
        break;
    case BarSeverity::Error:
        fill = Style().ColorOf("bar.error.bg", Color::Hex(0xFFFDF3F2));
        band = Style().ColorOf("bar.error.accent", Color::Hex(0xFFC42B1C));
        break;
    default:
        fill = Style().ColorOf("bar.info.bg", Color::Hex(0xFFF3F6FC));
        band = Style().ColorOf("bar.info.accent", Color::Hex(0xFF0F6CBD));
        break;
    }
}

Size MessageBar::Measure(const Size& available, Renderer* renderer) {
    float w = available.w;
    float lineH = titleSpec_.lineHeight;
    float h = padY_ * 2.f + lineH;
    if (!text_.empty() && !title_.empty()) h += textSpec_.lineHeight;
    (void)renderer;
    return Size{ (std::min)(w, available.w), h };
}

Rect MessageBar::CloseRect() const {
    float s = 24.f;
    return Rect(rect_.R() - padX_ - s, rect_.y + (rect_.h - s) * 0.5f, s, s);
}

Rect MessageBar::ActionRect() const {
    if (actionLabel_.empty()) return Rect();
    float right = rect_.R() - padX_;
    if (closable_) right = CloseRect().x - 8.f;
    float w = 24.f + actionLabel_.size() * 14.f * 0.55f;
    return Rect(right - w, rect_.y + (rect_.h - 28.f) * 0.5f, w, 28.f);
}

Rect MessageBar::HitBounds() const { return rect_; }

void MessageBar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    Color fill, band;
    ColorsFor(fill, band);
    if (HasState(ControlState::Disabled)) fill = fill.WithAlpha(0.5f);

    dl.FillRound(rect_, radius_, fill);
    // 左侧状态竖条：3px，上下各留 1（跟着圆角走）
    dl.FillRound(Rect(rect_.x, rect_.y + 1.f, 3.f, rect_.h - 2.f), 1.5f, band);

    const std::wstring& fam = renderer.FamilyOfFile(L"icons.ttf");
    std::wstring iconFamily = fam.empty() ? detail::PickIconFont(renderer, L"") : fam;

    float x = rect_.x + padX_ + 4.f;
    uint32_t glyph = gInfo_;
    switch (severity_) {
    case BarSeverity::Success: glyph = gSuccess_; break;
    case BarSeverity::Warning: glyph = gWarning_; break;
    case BarSeverity::Error: glyph = gError_; break;
    default: break;
    }
    if (glyph) {
        TextSpec is;
        is.family = iconFamily;
        is.size = iconSize_;
        is.align = 1;
        std::wstring ch(1, (wchar_t)glyph);
        uint32_t gh = renderer.AddText(ch, is, is.size);
        Rect gb = renderer.TextBounds(gh);
        dl.Text(gh, Rect(x, rect_.y + (rect_.h - gb.h) * 0.5f, iconSize_, gb.h), band);
        x += iconSize_ + gap_;
    }

    float right = rect_.R() - padX_;
    if (closable_) {
        Rect cr = CloseRect();
        if (hotClose_) dl.FillRound(cr, 4.f, Color::Black(0.06f));
        right = cr.x - 8.f;
        if (gClose_) {
            TextSpec cs;
            cs.family = iconFamily;
            cs.size = 12.f;
            std::wstring ch(1, (wchar_t)gClose_);
            uint32_t gh = renderer.AddText(ch, cs, cs.size);
            Rect gb = renderer.TextBounds(gh);
            dl.Text(gh, Rect(cr.x + (cr.w - gb.w) * 0.5f, cr.y + (cr.h - gb.h) * 0.5f, gb.w, gb.h),
                    hotClose_ ? Style().ColorOf("bar.close.fg.hover", Color::Hex(0xFF1B1B1B)) : closeFg_);
        }
    }

    Rect ar = ActionRect();
    if (!ar.Empty()) {
        if (hotAction_) dl.FillRound(ar, 4.f, Color::Black(0.05f));
        uint32_t ah = renderer.AddText(actionLabel_, textSpec_, ar.w);
        Rect ab = renderer.TextBounds(ah);
        dl.Text(ah, Rect(ar.x + (ar.w - ab.w) * 0.5f, ar.y + (ar.h - ab.h) * 0.5f, ab.w + 1.f, ab.h),
                actionFg_);
        right = ar.x - 12.f;
    }

    float textW = (std::max)(40.f, right - x);
    if (!title_.empty()) {
        uint32_t th = renderer.AddText(title_, titleSpec_, textW);
        Rect tb = renderer.TextBounds(th);
        float ty = text_.empty() ? rect_.y + (rect_.h - tb.h) * 0.5f : rect_.y + padY_ - 1.f;
        dl.Text(th, Rect(x, ty, tb.w + 1.f, tb.h), fg_);
    }
    if (!text_.empty()) {
        uint32_t th = renderer.AddText(text_, textSpec_, textW);
        Rect tb = renderer.TextBounds(th);
        float ty = title_.empty() ? rect_.y + (rect_.h - tb.h) * 0.5f : rect_.y + padY_ + titleSpec_.lineHeight;
        dl.Text(th, Rect(x, ty, tb.w + 1.f, tb.h), fgSub_);
    }
}

void MessageBar::OnPointerDown(const Point& p) {
    (void)p;
}

void MessageBar::OnPointerUp(const Point& p) {
    if (closable_ && CloseRect().Contains(p)) {
        SetStateBit(ControlState::Hovered, false);
        if (onClose_) onClose_();
        return;
    }
    if (!ActionRect().Empty() && ActionRect().Contains(p)) {
        if (onAction_) onAction_();
    }
}

void MessageBar::OnPointerMove(const Point& p) {
    bool hc = closable_ && CloseRect().Contains(p);
    bool ha = !ActionRect().Empty() && ActionRect().Contains(p);
    if (hc != hotClose_ || ha != hotAction_) {
        hotClose_ = hc;
        hotAction_ = ha;
        Invalidate();
    }
}

void MessageBar::OnKeyDown(int vk) {
    if (vk == 0x1B && closable_ && onClose_) onClose_();
}

} // namespace xgui
