// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/AppBar.h"

#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

AppBarButton::AppBarButton() : Control("appbar") { SetElevationMotion(120.f); }

void AppBarButton::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    FirePress();
}

void AppBarButton::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bgRest_ = s.ColorOf("appbar.bg", Color::Transparent());
    bgHover_ = s.ColorOf("appbar.bg.hover", Color::Hex(0x0D000000));
    bgPressed_ = s.ColorOf("appbar.bg.pressed", Color::Hex(0x15000000));
    bgChecked_ = s.ColorOf("appbar.bg.checked", Color::Hex(0x190F6CBD));
    bgCheckedHover_ = s.ColorOf("appbar.bg.checked.hover", Color::Hex(0x290F6CBD));
    fg_ = s.ColorOf("appbar.fg", Color::Hex(0xFF1B1B1B));
    fgDisabled_ = s.ColorOf("appbar.fg.disabled", Color::Hex(0xFFBDBDBD));
    fgChecked_ = s.ColorOf("appbar.fg.checked", Color::Hex(0xFF0F6CBD));
    focusRing_ = s.ColorOf("appbar.focusRing", Color::Hex(0xFF1B1B1B));

    radius_ = s.Number("appbar.radius", radius_);
    padH_ = s.Number("appbar.paddingH", padH_);
    minW_ = s.Number("appbar.minWidth", minW_);
    minH_ = s.Number("appbar.minHeight", minH_);
    iconSize_ = s.Number("appbar.icon.size", iconSize_);
    labelSize_ = s.Number("appbar.label.size", labelSize_);
    gap_ = s.Number("appbar.gap", gap_);
    labelSpec_.family = s.TextOf("appbar.label.family", s.TextOf("font.family", L"Segoe UI").c_str());
    labelSpec_.size = labelSize_;
    labelSpec_.weight = (int)s.Number("appbar.label.weight", 400.f);
    labelSpec_.lineHeight = s.Number("appbar.label.line", 16.f);
    iconFileRegular_ = s.TextOf("icon.file.regular", L"icons.ttf");
    iconFileFilled_ = s.TextOf("icon.file.filled", L"icons-filled.ttf");
}

Size AppBarButton::Measure(const Size& available, Renderer* renderer) {
    if (compact_) {
        return Size{ (std::min)(40.f, available.w), (std::min)(40.f, available.h) };
    }
    float w = minW_;
    float labelH = labelSpec_.lineHeight;
    if (!label_.empty() && renderer) {
        uint32_t h = renderer->AddText(label_, labelSpec_, 1e6f);
        Rect b = renderer->TextBounds(h);
        w = (std::max)(w, b.w + padH_ * 2.f);
        if (b.h > labelH) labelH = b.h;
    }
    float h = (std::max)(minH_, iconSize_ + gap_ + labelH + 12.f);
    return Size{ (std::min)(w, available.w), (std::min)(h, available.h) };
}

void AppBarButton::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;
    const bool dis = HasState(ControlState::Disabled);
    const bool foc = HasState(ControlState::Focused) && FocusVisible();
    const bool chk = IsCheckedVisual();
    const float hovT = HoverT();
    const float prsT = PressT();

    Color bg = bgRest_;
    if (chk) {
        bg = Blend(bgChecked_, bgCheckedHover_, bgCheckedHover_, hovT, prsT);
    } else {
        bg = Blend(bgRest_, bgHover_, bgPressed_, hovT, prsT);
    }
    if (dis) bg = bgRest_;
    const Color fg = dis ? fgDisabled_ : (chk ? fgChecked_ : fg_);
    const float r = EffectiveRadius(radius_, rect_.w, rect_.h);

    if (bg.a > 0.f) dl.FillRound(rect_, r, bg);
    if (foc) dl.StrokeRound(rect_.Inflate(2.f), r + 2.f, 2.f, focusRing_);

    // 图标字体
    std::wstring iconFamily;
    if (glyph_) {
        const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
        const std::wstring& fill = renderer.FamilyOfFile(iconFileFilled_);
        iconFamily = glyphFilled_ ? (fill.empty() ? reg : fill) : (reg.empty() ? fill : reg);
        if (iconFamily.empty()) iconFamily = detail::PickIconFont(renderer, L"");
    }

    if (compact_) {
        if (!glyph_) return;
        TextSpec g;
        g.family = iconFamily;
        g.size = iconSize_;
        std::wstring ch(1, (wchar_t)glyph_);
        uint32_t gh = renderer.AddText(ch, g, iconSize_);
        Rect gb = renderer.TextBounds(gh);
        dl.Text(gh, Rect(rect_.x + (rect_.w - gb.w) * 0.5f, detail::CenterY(rect_, gb.h), gb.w,
                         gb.h), fg);
        return;
    }

    // 竖排：图标在上、标签在下，整组按实测高度垂直居中
    uint32_t th = 0;
    Rect tb;
    float labelH = 0.f;
    if (!label_.empty()) {
        th = renderer.AddText(label_, labelSpec_, 1e6f);
        tb = renderer.TextBounds(th);
        labelH = tb.h;
    }

    uint32_t gh = 0;
    Rect gb;
    if (glyph_) {
        TextSpec g;
        g.family = iconFamily;
        g.size = iconSize_;
        std::wstring ch(1, (wchar_t)glyph_);
        gh = renderer.AddText(ch, g, iconSize_);
        gb = renderer.TextBounds(gh);
    }

    const float contentH = (gh ? gb.h : 0.f) + (th && gh ? gap_ : 0.f) + labelH;
    float y = rect_.y + (rect_.h - contentH) * 0.5f;

    if (gh) {
        // 图标按字形实际宽度居中，别用字号硬占位——ink 只有 0.75em
        dl.Text(gh, Rect(rect_.x + (rect_.w - gb.w) * 0.5f, y, gb.w, gb.h), fg);
        y += gb.h + gap_;
    }
    if (th) {
        dl.Text(th, Rect(rect_.x + (rect_.w - tb.w) * 0.5f, y, tb.w + 1.f, tb.h), fg);
    }
}

// ---------------------------------------------------------------- Toggle

AppBarToggleButton::AppBarToggleButton() : AppBarButton() {
    A11y().role = "checkbox";
}

void AppBarToggleButton::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    const bool on = !Toggled();
    SetStateBit(ControlState::Checked, on);
    FirePress();
    if (onToggle_) onToggle_(on);
}

// ---------------------------------------------------------------- Separator

AppBarSeparator::AppBarSeparator() : Control("appbarseparator") {}

void AppBarSeparator::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    color_ = s.ColorOf("appbarseparator.color", Color::Hex(0xFFE5E5E5));
    thick_ = s.Number("appbarseparator.thickness", thick_);
    extent_ = s.Number("appbarseparator.extent", extent_);
}

Size AppBarSeparator::Measure(const Size& available, Renderer* r) {
    (void)r;
    return Size{ (std::min)(thick_ + 8.f, available.w), (std::min)(extent_, available.h) };
}

void AppBarSeparator::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    (void)renderer;
    if (rect_.Empty()) return;
    float x = std::floor(rect_.x + rect_.w * 0.5f) + 0.5f;   // 1px 落在像素中心
    dl.FillRect(Rect(x, rect_.y, thick_, rect_.h), color_);
}

} // namespace xgui
