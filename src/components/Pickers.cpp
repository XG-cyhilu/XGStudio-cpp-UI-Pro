// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Pickers.h"

#include "xgui/Shapes.h"

#include "Support.h"

#include <windows.h>

#include <algorithm>
#include <cwchar>

namespace xgui {

namespace {

constexpr int kRows = 7;          // 列窗口里能看到的行数
constexpr int kMinStep = 5;       // 分钟步进

int MinuteCount() { return 60 / kMinStep; }

} // namespace

// ---------------------------------------------------------------- TimeFlyout

TimeFlyout::TimeFlyout() : Popup("timeflyout") {
    SetPlacement(0);
    SetGap(4.f);
    SetDismissOnEsc(true);
    SetDismissOnOutside(true);
}

void TimeFlyout::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    cardBg_ = s.ColorOf("flyout.bg", Color::Hex(0xFFFFFFFF));
    cardStroke_ = s.ColorOf("flyout.stroke", Color::Hex(0xFFE0E0E0));
    rowHot_ = s.ColorOf("flyout.row.hover", Color::Hex(0x0F000000));
    rowSel_ = s.ColorOf("flyout.row.selected", Color::Hex(0x190F6CBD));
    fg_ = s.ColorOf("flyout.fg", Color::Hex(0xFF1B1B1B));
    fgMuted_ = s.ColorOf("flyout.fg.muted", Color::Hex(0xFF8A8A8A));
    accent_ = s.ColorOf("accent", Color::Hex(0xFF0F6CBD));
    rowH_ = s.Number("timepicker.row.height", 26.f);
    colW_ = s.Number("timepicker.col.width", 60.f);
    arrowH_ = s.Number("timepicker.arrow.height", 20.f);
    pad_ = s.Number("timepicker.pad", 8.f);
}

void TimeFlyout::SetValue(int hour, int minute) {
    hour_ = std::clamp(hour, 0, 23);
    minute_ = std::clamp(minute / kMinStep * kMinStep, 0, 55);
    ScrollTo(hourTop_, hour_, 24);
    ScrollTo(minuteTop_, minute_ / kMinStep, MinuteCount());
    Invalidate();
}

void TimeFlyout::ScrollTo(int& top, int value, int count) {
    top = value - kRows / 2;
    const int maxTop = (std::max)(0, count - kRows);
    if (top < 0) top = 0;
    if (top > maxTop) top = maxTop;
}

Size TimeFlyout::MeasurePopup(Renderer*, const Rect& client) {
    (void)client;
    const float h = pad_ * 2.f + 18.f + arrowH_ * 2.f + rowH_ * kRows;
    const float w = pad_ * 2.f + colW_ * 2.f + 8.f;
    return Size{ w, h };
}

void TimeFlyout::LayoutColumns() {
    const float x0 = rect_.x + pad_;
    const float x1 = x0 + colW_ + 8.f;
    const float top = rect_.y + pad_ + 18.f;   // 让出列标题那一行
    const float listY = top + arrowH_;

    hourUp_ = Rect(x0, top, colW_, arrowH_);
    hourList_ = Rect(x0, listY, colW_, rowH_ * kRows);
    hourDown_ = Rect(x0, listY + rowH_ * kRows, colW_, arrowH_);

    minuteUp_ = Rect(x1, top, colW_, arrowH_);
    minuteList_ = Rect(x1, listY, colW_, rowH_ * kRows);
    minuteDown_ = Rect(x1, listY + rowH_ * kRows, colW_, arrowH_);
}

void TimeFlyout::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;
    PaintCard(dl, rect_, 6.f, cardBg_, cardStroke_);
    LayoutColumns();

    TextSpec spec;
    spec.family = L"Microsoft YaHei UI";
    spec.size = 14.f;
    spec.lineHeight = rowH_;
    spec.align = 1;

    TextSpec icon;
    const std::wstring& reg = renderer.FamilyOfFile(L"icons.ttf");
    const std::wstring& fill = renderer.FamilyOfFile(L"icons-filled.ttf");
    icon.family = reg.empty() ? fill : reg;
    if (icon.family.empty()) icon.family = detail::PickIconFont(renderer, L"");
    icon.size = 14.f;
    icon.align = 1;

    auto chevron = [&](const Rect& box, uint32_t cp) {
        if (!cp) return;
        std::wstring ch(1, (wchar_t)cp);
        uint32_t h2 = renderer.AddText(ch, icon, 26.f);
        Rect b = renderer.TextBounds(h2);
        dl.Text(h2, Rect(box.x + (box.w - b.w) * 0.5f, detail::CenterY(box, b.h), b.w, b.h),
                fg_);
    };
    chevron(hourUp_, upCp_);
    chevron(hourDown_, downCp_);
    chevron(minuteUp_, upCp_);
    chevron(minuteDown_, downCp_);

    // 列标题：告诉用户哪列是小时、哪列是分钟
    {
        TextSpec cap = spec;
        cap.size = 11.f;
        const wchar_t* caps[2] = { L"时", L"分" };
        const float xs[2] = { hourList_.x, minuteList_.x };
        for (int i = 0; i < 2; ++i) {
            uint32_t h2 = renderer.AddText(caps[i], cap, colW_);
            Rect b = renderer.TextBounds(h2);
            dl.Text(h2, Rect(xs[i], rect_.y + pad_ + (18.f - b.h) * 0.5f, colW_, b.h), fgMuted_);
        }
    }

    auto column = [&](const Rect& list, int top, int count, int value, int unit) {
        const int cur = unit > 1 ? value / unit : value;
        for (int i = 0; i < kRows; ++i) {
            const int v = top + i;
            if (v >= count) break;
            Rect row(list.x, list.y + (float)i * rowH_, list.w, rowH_);
            const bool sel = (v == cur);
            if (sel) dl.FillRound(row.Inflate(-2.f), 4.f, rowSel_);
            wchar_t buf[8];
            swprintf_s(buf, L"%02d", v * unit);
            uint32_t h = renderer.AddText(buf, spec, row.w);
            Rect b = renderer.TextBounds(h);
            dl.Text(h, Rect(row.x, detail::CenterY(row, b.h), row.w, b.h), sel ? accent_ : fg_);
        }
    };
    column(hourList_, hourTop_, 24, hour_, 1);
    column(minuteList_, minuteTop_, MinuteCount(), minute_, kMinStep);
}

void TimeFlyout::Pick(int hour, int minute) {
    hour_ = hour;
    minute_ = minute;
    if (onPick_) onPick_(hour_, minute_);
    Close();
}

void TimeFlyout::OnPointerDown(const Point& p) {
    LayoutColumns();
    if (hourUp_.Contains(p)) {
        hourTop_ = (std::max)(0, hourTop_ - 1);
        Invalidate();
        return;
    }
    if (hourDown_.Contains(p)) {
        const int maxTop = (std::max)(0, 24 - kRows);
        hourTop_ = (std::min)(maxTop, hourTop_ + 1);
        Invalidate();
        return;
    }
    if (minuteUp_.Contains(p)) {
        minuteTop_ = (std::max)(0, minuteTop_ - 1);
        Invalidate();
        return;
    }
    if (minuteDown_.Contains(p)) {
        const int maxTop = (std::max)(0, MinuteCount() - kRows);
        minuteTop_ = (std::min)(maxTop, minuteTop_ + 1);
        Invalidate();
        return;
    }
    if (hourList_.Contains(p)) {
        const int idx = hourTop_ + (int)((p.y - hourList_.y) / rowH_);
        if (idx >= 0 && idx < 24) Pick(idx, minute_);
        return;
    }
    if (minuteList_.Contains(p)) {
        const int idx = minuteTop_ + (int)((p.y - minuteList_.y) / rowH_);
        const int count = MinuteCount();
        if (idx >= 0 && idx < count) Pick(hour_, idx * kMinStep);
        return;
    }
}

bool TimeFlyout::PopupKey(int vk) {
    switch (vk) {
    case VK_UP:   hour_ = (hour_ + 23) % 24; ScrollTo(hourTop_, hour_, 24); Invalidate(); return true;
    case VK_DOWN: hour_ = (hour_ + 1) % 24; ScrollTo(hourTop_, hour_, 24); Invalidate(); return true;
    case VK_LEFT:
        minute_ = (minute_ - kMinStep + 60) % 60;
        ScrollTo(minuteTop_, minute_ / kMinStep, MinuteCount());
        Invalidate();
        return true;
    case VK_RIGHT:
        minute_ = (minute_ + kMinStep) % 60;
        ScrollTo(minuteTop_, minute_ / kMinStep, MinuteCount());
        Invalidate();
        return true;
    case VK_RETURN:
        Pick(hour_, minute_);
        return true;
    default:
        return false;
    }
}

// ---------------------------------------------------------------- TimePicker

TimePicker::TimePicker() : Control("timepicker") { A11y().role = "time picker"; }
TimePicker::~TimePicker() = default;

void TimePicker::SetTime(int hour, int minute) {
    hour_ = std::clamp(hour, 0, 23);
    minute_ = std::clamp(minute, 0, 59);
    Invalidate();
}

std::wstring TimePicker::fmt() const {
    wchar_t buf[16];
    swprintf_s(buf, L"%02d:%02d", hour_, minute_);
    return buf;
}

void TimePicker::Step(int dir) {
    if (HasState(ControlState::Disabled)) return;
    int total = hour_ * 60 + minute_ + dir * 15;
    total = (total % 1440 + 1440) % 1440;
    hour_ = total / 60;
    minute_ = total % 60;
    if (onChange_) onChange_(hour_, minute_);
    Invalidate();
}

void TimePicker::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("timepicker.bg", Color::Hex(0xFFFFFFFF));
    bgHover_ = s.ColorOf("timepicker.bg.hover", Color::Hex(0xFFF5F5F5));
    bgPressed_ = s.ColorOf("timepicker.bg.pressed", Color::Hex(0xFFEDEDED));
    bgDisabled_ = s.ColorOf("timepicker.bg.disabled", Color::Hex(0xFFF0F0F0));
    fg_ = s.ColorOf("timepicker.fg", Color::Hex(0xFF1B1B1B));
    fgDisabled_ = s.ColorOf("timepicker.fg.disabled", Color::Hex(0xFFBDBDBD));
    stroke_ = s.ColorOf("timepicker.stroke", Color::Hex(0xFFD1D1D1));
    strokeHover_ = s.ColorOf("timepicker.stroke.hover", Color::Hex(0xFF9E9E9E));
    focusRing_ = s.ColorOf("timepicker.focus", Color::Hex(0xFF1B1B1B));
    radius_ = s.Number("timepicker.radius", 4.f);
    padH_ = s.Number("timepicker.padH", 12.f);
    minH_ = s.Number("timepicker.minHeight", 32.f);
    gap_ = s.Number("timepicker.gap", 8.f);
    iconSize_ = s.Number("timepicker.icon.size", 16.f);
    spec_.family = L"Microsoft YaHei UI";
    spec_.size = s.Number("timepicker.font.size", 14.f);
    spec_.lineHeight = s.Number("timepicker.font.line", 20.f);
    iconFileRegular_ = s.TextOf("button.icon.file.regular", L"icons.ttf");
    iconFileFilled_ = s.TextOf("button.icon.file.filled", L"icons-filled.ttf");
}

Size TimePicker::Measure(const Size& available, Renderer* renderer) {
    float w = padH_ * 2.f + 64.f;
    if (clock_) w += iconSize_ + gap_;
    float h = (std::min)(minH_, available.h > 0.f ? available.h : minH_);
    (void)renderer;
    return Size{ (std::min)(w, available.w), h };
}

void TimePicker::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;
    const bool dis = HasState(ControlState::Disabled);
    const bool hov = HasState(ControlState::Hovered) || HoverT() > 0.01f;
    const bool prs = HasState(ControlState::Pressed);
    const float r = EffectiveRadius(radius_, rect_.w, rect_.h);

    Color bg = dis ? bgDisabled_ : (prs ? bgPressed_ : (hov ? bgHover_ : bg_));
    Color stroke = dis ? Color::Hex(0xFFE5E5E5) : (hov ? strokeHover_ : stroke_);
    dl.FillRound(rect_, r, bg);
    dl.StrokeRound(rect_, r, 1.f, stroke);
    if (HasState(ControlState::Focused)) dl.StrokeRound(rect_.Inflate(2.f), r + 2.f, 2.f, focusRing_);

    float x = rect_.x + padH_;
    if (clock_) {
        TextSpec g;
        const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
        const std::wstring& fill = renderer.FamilyOfFile(iconFileFilled_);
        g.family = reg.empty() ? fill : reg;
        if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
        g.size = iconSize_;
        g.align = 1;
        std::wstring ch(1, (wchar_t)clock_);
        uint32_t h = renderer.AddText(ch, g, iconSize_ * 2.f);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(x + (iconSize_ - b.w) * 0.5f, detail::CenterY(rect_, b.h), b.w, b.h),
                dis ? fgDisabled_ : Color::Hex(0xFF5C5C5C));
        x += (std::max)(iconSize_, b.w) + gap_;
    }

    std::wstring t = fmt();
    uint32_t h = renderer.AddText(t, spec_, rect_.R() - x - padH_);
    Rect b = renderer.TextBounds(h);
    dl.Text(h, Rect(x, detail::CenterY(rect_, b.h), b.w, b.h), dis ? fgDisabled_ : fg_);
}

void TimePicker::OnPointerDown(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    if (!HitBounds().Contains(p)) return;
    if (FlyoutOpen()) CloseFlyout();
    else OpenFlyout();
}

void TimePicker::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (FlyoutOpen()) CloseFlyout();
    else OpenFlyout();
}

void TimePicker::OnKeyDown(int vk) {
    if (HasState(ControlState::Disabled)) return;
    if (vk == VK_UP) { Step(+1); return; }
    if (vk == VK_DOWN) { Step(-1); return; }
    if (vk == VK_RETURN || vk == VK_SPACE) { OnActivate(); return; }
}

bool TimePicker::Tick(float) { return false; }

bool TimePicker::FlyoutOpen() const { return flyout_ && flyout_->IsOpen(); }

void TimePicker::OpenFlyout() {
    if (!flyout_) {
        flyout_ = std::make_unique<TimeFlyout>();
        flyout_->SetOwner(this);
        flyout_->SetGlyphs(upCp_ ? upCp_ : 62135, downCp_ ? downCp_ : 62116);   // chevron up / down
        flyout_->SetOnClosed([this] {
            SetStateBit(ControlState::Focused, false);
            Invalidate();
        });
        flyout_->SetOnPick([this](int h, int m) {
            hour_ = h;
            minute_ = m;
            if (onChange_) onChange_(h, m);
            Invalidate();
        });
    }
    flyout_->SetAnchor(rect_);
    flyout_->SetValue(hour_, minute_);
    flyout_->Open();
    SetStateBit(ControlState::Focused, true);
}

void TimePicker::CloseFlyout() {
    if (flyout_) flyout_->Close();
    SetStateBit(ControlState::Focused, false);
}

} // namespace xgui
