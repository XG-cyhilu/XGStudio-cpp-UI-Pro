// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Pickers.h"

#include "xgui/Shapes.h"

#include "Support.h"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <cmath>
#include <ctime>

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

// ---------------------------------------------------------------- CalendarFlyout

CalendarFlyout::CalendarFlyout() : Popup("calendarflyout") {
    SetPlacement(0);
    SetGap(4.f);
    SetDismissOnEsc(true);
    SetDismissOnOutside(true);
}

int CalendarFlyout::DaysIn(int year, int month) {
    static const int kDays[] = { 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) return 29;
    return kDays[month];
}

int CalendarFlyout::WeekdayOf(int year, int month, int day) {
    std::tm t{};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = 12;
    std::mktime(&t);
    return t.tm_wday;   // 0 = 周日
}

void CalendarFlyout::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    cardBg_ = s.ColorOf("flyout.bg", Color::Hex(0xFFFFFFFF));
    cardStroke_ = s.ColorOf("flyout.stroke", Color::Hex(0xFFE0E0E0));
    fg_ = s.ColorOf("flyout.fg", Color::Hex(0xFF1B1B1B));
    fgMuted_ = s.ColorOf("flyout.fg.muted", Color::Hex(0xFF9E9E9E));
    hotBg_ = s.ColorOf("flyout.row.hover", Color::Hex(0x0F000000));
    const Color accent = s.ColorOf("accent", Color::Hex(0xFF0F6CBD));
    selBg_ = accent;
    selFg_ = Color::Hex(0xFFFFFFFF);
    todayStroke_ = accent;
    cell_ = s.Number("calendar.cell", 32.f);
    headH_ = s.Number("calendar.head.height", 36.f);
    weekH_ = s.Number("calendar.week.height", 22.f);
    pad_ = s.Number("calendar.pad", 10.f);
}

void CalendarFlyout::SetDate(int year, int month, int day) {
    year_ = year;
    month_ = std::clamp(month, 1, 12);
    day_ = std::clamp(day, 1, DaysIn(year_, month_));
    viewYear_ = year_;
    viewMonth_ = month_;
    Invalidate();
}

void CalendarFlyout::ClampDay() {
    const int max = DaysIn(year_, month_);
    if (day_ > max) day_ = max;
    if (day_ < 1) day_ = 1;
}

Size CalendarFlyout::MeasurePopup(Renderer*, const Rect&) {
    return Size{ pad_ * 2.f + cell_ * 7.f, pad_ * 2.f + headH_ + weekH_ + cell_ * 6.f };
}

void CalendarFlyout::LayoutGrid() {
    grid_ = Rect(rect_.x + pad_, rect_.y + pad_ + headH_ + weekH_, cell_ * 7.f, cell_ * 6.f);
    const float headY = rect_.y + pad_;
    prevBtn_ = Rect(rect_.x + pad_, headY, 28.f, 28.f);
    nextBtn_ = Rect(rect_.R() - pad_ - 28.f, headY, 28.f, 28.f);
}

void CalendarFlyout::ShiftMonth(int delta) {
    int m = viewMonth_ + delta;
    int y = viewYear_;
    while (m < 1) { m += 12; --y; }
    while (m > 12) { m -= 12; ++y; }
    viewYear_ = y;
    viewMonth_ = m;
    Invalidate();
}

void CalendarFlyout::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;
    PaintCard(dl, rect_, 6.f, cardBg_, cardStroke_);
    LayoutGrid();

    TextSpec spec;
    spec.family = L"Microsoft YaHei UI";
    spec.size = 13.f;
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
        uint32_t h = renderer.AddText(ch, icon, 26.f);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(box.x + (box.w - b.w) * 0.5f, detail::CenterY(box, b.h), b.w, b.h), fg_);
    };
    chevron(prevBtn_, prevCp_);
    chevron(nextBtn_, nextCp_);

    // 月份标题
    {
        TextSpec cap = spec;
        cap.size = 14.f;
        wchar_t buf[32];
        swprintf_s(buf, L"%d年%d月", viewYear_, viewMonth_);
        uint32_t h = renderer.AddText(buf, cap, rect_.w);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(rect_.x, rect_.y + pad_ + (28.f - b.h) * 0.5f, rect_.w, b.h), fg_);
    }

    // 星期表头
    {
        static const wchar_t* kWeek[7] = { L"日", L"一", L"二", L"三", L"四", L"五", L"六" };
        TextSpec wk = spec;
        wk.size = 11.f;
        for (int i = 0; i < 7; ++i) {
            uint32_t h = renderer.AddText(kWeek[i], wk, cell_);
            Rect b = renderer.TextBounds(h);
            dl.Text(h, Rect(grid_.x + (float)i * cell_, rect_.y + pad_ + headH_ + (weekH_ - b.h) * 0.5f,
                            cell_, b.h),
                    fgMuted_);
        }
    }

    // 日期网格
    SYSTEMTIME now;
    GetLocalTime(&now);
    const int firstDow = WeekdayOf(viewYear_, viewMonth_, 1);
    const int days = DaysIn(viewYear_, viewMonth_);
    const int prevDays = DaysIn(viewMonth_ == 1 ? viewYear_ - 1 : viewYear_, viewMonth_ == 1 ? 12 : viewMonth_ - 1);

    for (int i = 0; i < 42; ++i) {
        const int col = i % 7;
        const int row = i / 7;
        Rect cellR(grid_.x + (float)col * cell_, grid_.y + (float)row * cell_, cell_, cell_);

        int num = 0;
        bool inMonth = true;
        if (i < firstDow) {
            num = prevDays - (firstDow - 1 - i);
            inMonth = false;
        } else if (i - firstDow + 1 > days) {
            num = i - firstDow + 1 - days;
            inMonth = false;
        } else {
            num = i - firstDow + 1;
        }

        const bool sel = inMonth && num == day_ && viewYear_ == year_ && viewMonth_ == month_;
        const bool today = inMonth && num == now.wDay && (int)now.wMonth == viewMonth_ &&
                           (int)now.wYear == viewYear_;

        Rect pill = cellR.Inflate(-2.f);
        if (sel) dl.FillRound(pill, 4.f, selBg_);
        else if (today) dl.StrokeRound(pill, 4.f, 1.f, todayStroke_);

        wchar_t buf[8];
        swprintf_s(buf, L"%d", num);
        TextSpec ds = spec;
        ds.size = 12.f;
        uint32_t h = renderer.AddText(buf, ds, cell_);
        Rect b = renderer.TextBounds(h);
        const Color c = sel ? selFg_ : (inMonth ? fg_ : fgMuted_);
        dl.Text(h, Rect(cellR.x, cellR.y + (cell_ - b.h) * 0.5f, cell_, b.h), c);
    }
}

void CalendarFlyout::OnPointerDown(const Point& p) {
    LayoutGrid();
    if (prevBtn_.Contains(p)) { ShiftMonth(-1); return; }
    if (nextBtn_.Contains(p)) { ShiftMonth(+1); return; }
    if (!grid_.Contains(p)) return;

    const int col = (int)((p.x - grid_.x) / cell_);
    const int row = (int)((p.y - grid_.y) / cell_);
    if (col < 0 || col > 6 || row < 0 || row > 5) return;
    const int idx = row * 7 + col;
    const int firstDow = WeekdayOf(viewYear_, viewMonth_, 1);
    const int days = DaysIn(viewYear_, viewMonth_);

    if (idx < firstDow) {
        ShiftMonth(-1);
        day_ = DaysIn(viewYear_, viewMonth_) - (firstDow - 1 - idx);
    } else if (idx - firstDow + 1 > days) {
        ShiftMonth(+1);
        day_ = idx - firstDow + 1 - days;
    } else {
        day_ = idx - firstDow + 1;
    }
    year_ = viewYear_;
    month_ = viewMonth_;
    if (onPick_) onPick_(year_, month_, day_);
    Close();
}

bool CalendarFlyout::PopupKey(int vk) {
    if (vk == VK_LEFT || vk == VK_RIGHT) {
        const int delta = (vk == VK_LEFT) ? -1 : +1;
        int total = year_ * 372 + (month_ - 1) * 31 + (day_ - 1) + delta;
        // 简单按天推移，跨月交给 mktime 归一
        std::tm t{};
        t.tm_year = year_ - 1900;
        t.tm_mon = month_ - 1;
        t.tm_mday = day_ + delta;
        t.tm_hour = 12;
        std::mktime(&t);
        year_ = t.tm_year + 1900;
        month_ = t.tm_mon + 1;
        day_ = t.tm_mday;
        viewYear_ = year_;
        viewMonth_ = month_;
        (void)total;
        Invalidate();
        return true;
    }
    if (vk == VK_UP || vk == VK_DOWN) {
        std::tm t{};
        t.tm_year = year_ - 1900;
        t.tm_mon = month_ - 1;
        t.tm_mday = day_ + (vk == VK_UP ? -7 : 7);
        t.tm_hour = 12;
        std::mktime(&t);
        year_ = t.tm_year + 1900;
        month_ = t.tm_mon + 1;
        day_ = t.tm_mday;
        viewYear_ = year_;
        viewMonth_ = month_;
        Invalidate();
        return true;
    }
    if (vk == VK_RETURN) {
        if (onPick_) onPick_(year_, month_, day_);
        Close();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- DatePicker

DatePicker::DatePicker() : Control("datepicker") { A11y().role = "date picker"; }
DatePicker::~DatePicker() = default;

void DatePicker::SetDate(int year, int month, int day) {
    year_ = year;
    month_ = std::clamp(month, 1, 12);
    day_ = std::clamp(day, 1, CalendarFlyout::DaysIn(year_, month_));
    Invalidate();
}

std::wstring DatePicker::Text() const {
    wchar_t buf[24];
    swprintf_s(buf, L"%04d/%02d/%02d", year_, month_, day_);
    return buf;
}

void DatePicker::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("datepicker.bg", Color::Hex(0xFFFFFFFF));
    bgHover_ = s.ColorOf("datepicker.bg.hover", Color::Hex(0xFFF5F5F5));
    bgPressed_ = s.ColorOf("datepicker.bg.pressed", Color::Hex(0xFFEDEDED));
    bgDisabled_ = s.ColorOf("datepicker.bg.disabled", Color::Hex(0xFFF0F0F0));
    fg_ = s.ColorOf("datepicker.fg", Color::Hex(0xFF1B1B1B));
    fgDisabled_ = s.ColorOf("datepicker.fg.disabled", Color::Hex(0xFFBDBDBD));
    stroke_ = s.ColorOf("datepicker.stroke", Color::Hex(0xFFD1D1D1));
    strokeHover_ = s.ColorOf("datepicker.stroke.hover", Color::Hex(0xFF9E9E9E));
    focusRing_ = s.ColorOf("datepicker.focus", Color::Hex(0xFF1B1B1B));
    radius_ = s.Number("datepicker.radius", 4.f);
    padH_ = s.Number("datepicker.padH", 12.f);
    minH_ = s.Number("datepicker.minHeight", 32.f);
    gap_ = s.Number("datepicker.gap", 8.f);
    iconSize_ = s.Number("datepicker.icon.size", 16.f);
    spec_.family = L"Microsoft YaHei UI";
    spec_.size = s.Number("datepicker.font.size", 14.f);
    spec_.lineHeight = s.Number("datepicker.font.line", 20.f);
    iconFileRegular_ = s.TextOf("button.icon.file.regular", L"icons.ttf");
    iconFileFilled_ = s.TextOf("button.icon.file.filled", L"icons-filled.ttf");
}

Size DatePicker::Measure(const Size& available, Renderer*) {
    float w = padH_ * 2.f + 112.f;   // yyyy/MM/dd
    if (calendar_) w += iconSize_ + gap_;
    const float h = (std::min)(minH_, available.h > 0.f ? available.h : minH_);
    return Size{ (std::min)(w, available.w), h };
}

void DatePicker::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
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
    if (calendar_) {
        TextSpec g;
        const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
        const std::wstring& fill = renderer.FamilyOfFile(iconFileFilled_);
        g.family = reg.empty() ? fill : reg;
        if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
        g.size = iconSize_;
        g.align = 1;
        std::wstring ch(1, (wchar_t)calendar_);
        uint32_t h = renderer.AddText(ch, g, iconSize_ * 2.f);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(x + (iconSize_ - b.w) * 0.5f, detail::CenterY(rect_, b.h), b.w, b.h),
                dis ? fgDisabled_ : Color::Hex(0xFF5C5C5C));
        x += (std::max)(iconSize_, b.w) + gap_;
    }

    std::wstring t = Text();
    uint32_t h = renderer.AddText(t, spec_, rect_.R() - x - padH_);
    Rect b = renderer.TextBounds(h);
    dl.Text(h, Rect(x, detail::CenterY(rect_, b.h), b.w, b.h), dis ? fgDisabled_ : fg_);
}

bool DatePicker::FlyoutOpen() const { return flyout_ && flyout_->IsOpen(); }

void DatePicker::OpenFlyout() {
    if (!flyout_) {
        flyout_ = std::make_unique<CalendarFlyout>();
        flyout_->SetOwner(this);
        flyout_->SetGlyphs(62123, 62129);   // chevron left / right
        flyout_->SetOnPick([this](int y, int m, int d) {
            year_ = y;
            month_ = m;
            day_ = d;
            if (onChange_) onChange_(y, m, d);
            Invalidate();
        });
        flyout_->SetOnClosed([this] {
            SetStateBit(ControlState::Focused, false);
            Invalidate();
        });
    }
    flyout_->SetAnchor(rect_);
    flyout_->SetDate(year_, month_, day_);
    flyout_->Open();
    SetStateBit(ControlState::Focused, true);
}

void DatePicker::CloseFlyout() {
    if (flyout_) flyout_->Close();
    SetStateBit(ControlState::Focused, false);
}

void DatePicker::OnPointerDown(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    if (!HitBounds().Contains(p)) return;
    if (FlyoutOpen()) CloseFlyout();
    else OpenFlyout();
}

void DatePicker::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (FlyoutOpen()) CloseFlyout();
    else OpenFlyout();
}

void DatePicker::OnKeyDown(int vk) {
    if (HasState(ControlState::Disabled)) return;
    if (vk == VK_RETURN || vk == VK_SPACE) OnActivate();
}

// ---------------------------------------------------------------- ColorFlyout

ColorFlyout::ColorFlyout() : Popup("colorflyout") {
    SetPlacement(0);
    SetGap(4.f);
    SetDismissOnEsc(true);
    SetDismissOnOutside(true);
    BuildPalette();
}

Color ColorFlyout::Hsl(float h, float s, float l) {
    auto hue = [](float p, float q, float t) {
        if (t < 0.f) t += 1.f;
        if (t > 1.f) t -= 1.f;
        if (t < 1.f / 6.f) return p + (q - p) * 6.f * t;
        if (t < 1.f / 2.f) return q;
        if (t < 2.f / 3.f) return p + (q - p) * (2.f / 3.f - t) * 6.f;
        return p;
    };
    const float hh = h / 360.f;
    if (s <= 0.f) return Color(l, l, l, 1.f);
    const float q = l < 0.5f ? l * (1.f + s) : l + s - l * s;
    const float p = 2.f * l - q;
    return Color(hue(p, q, hh + 1.f / 3.f), hue(p, q, hh), hue(p, q, hh - 1.f / 3.f), 1.f);
}

void ColorFlyout::BuildPalette() {
    palette_.clear();
    // 5 行明度 × 8 列色相，最后一行给中性灰
    static const float kHue[8] = { 0.f, 28.f, 45.f, 95.f, 165.f, 205.f, 255.f, 320.f };
    static const float kLight[5] = { 0.82f, 0.66f, 0.50f, 0.36f, 0.24f };
    for (int r = 0; r < 5; ++r)
        for (int c = 0; c < 8; ++c) palette_.push_back(Hsl(kHue[c], 0.72f, kLight[r]));
    static const float kGray[8] = { 0.96f, 0.88f, 0.76f, 0.62f, 0.48f, 0.34f, 0.22f, 0.10f };
    for (int c = 0; c < 8; ++c) palette_.push_back(Color(kGray[c], kGray[c], kGray[c], 1.f));
}

void ColorFlyout::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    cardBg_ = s.ColorOf("flyout.bg", Color::Hex(0xFFFFFFFF));
    cardStroke_ = s.ColorOf("flyout.stroke", Color::Hex(0xFFE0E0E0));
    fg_ = s.ColorOf("flyout.fg", Color::Hex(0xFF1B1B1B));
    selRing_ = s.ColorOf("accent", Color::Hex(0xFF0F6CBD));
    cell_ = s.Number("colorpicker.cell", 20.f);
    gap_ = s.Number("colorpicker.gap", 4.f);
    pad_ = s.Number("colorpicker.pad", 10.f);
    headH_ = s.Number("colorpicker.head", 30.f);
}

Size ColorFlyout::MeasurePopup(Renderer*, const Rect&) {
    const float w = pad_ * 2.f + cell_ * 8.f + gap_ * 7.f;
    const float h = pad_ * 2.f + headH_ + 6.f + cell_ * 6.f + gap_ * 5.f;
    return Size{ w, h };
}

Rect ColorFlyout::SwatchAt(int row, int col) const {
    return Rect(grid_.x + (float)col * (cell_ + gap_), grid_.y + (float)row * (cell_ + gap_), cell_, cell_);
}

void ColorFlyout::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;
    PaintCard(dl, rect_, 6.f, cardBg_, cardStroke_);

    grid_ = Rect(rect_.x + pad_, rect_.y + pad_ + headH_ + 6.f,
                 cell_ * 8.f + gap_ * 7.f, cell_ * 6.f + gap_ * 5.f);

    // 顶部：当前色块 + 十六进制
    Rect sw(rect_.x + pad_, rect_.y + pad_, 44.f, headH_ - 4.f);
    dl.FillRound(sw, 4.f, color_);
    dl.StrokeRound(sw, 4.f, 1.f, Color::Hex(0x24000000));

    wchar_t buf[16];
    swprintf_s(buf, L"#%02X%02X%02X", (int)(color_.r * 255.f + 0.5f),
               (int)(color_.g * 255.f + 0.5f), (int)(color_.b * 255.f + 0.5f));
    TextSpec spec;
    spec.family = L"Microsoft YaHei UI";
    spec.size = 12.f;
    uint32_t h = renderer.AddText(buf, spec, 120.f);
    Rect b = renderer.TextBounds(h);
    dl.Text(h, Rect(sw.R() + 10.f, detail::CenterY(sw, b.h), b.w, b.h), fg_);

    for (int i = 0; i < (int)palette_.size(); ++i) {
        const Rect r = SwatchAt(i / 8, i % 8);
        dl.FillRound(r, 3.f, palette_[(size_t)i]);
        const Color& c = palette_[(size_t)i];
        const bool sel = std::fabs(c.r - color_.r) < 0.02f && std::fabs(c.g - color_.g) < 0.02f &&
                         std::fabs(c.b - color_.b) < 0.02f;
        dl.StrokeRound(r, 3.f, sel ? 2.f : 1.f, sel ? selRing_ : Color::Hex(0x1A000000));
    }
}

void ColorFlyout::OnPointerDown(const Point& p) {
    if (grid_.Empty()) return;
    for (int i = 0; i < (int)palette_.size(); ++i) {
        if (!SwatchAt(i / 8, i % 8).Contains(p)) continue;
        color_ = palette_[(size_t)i];
        if (onPick_) onPick_(color_);
        Close();
        return;
    }
}

// ---------------------------------------------------------------- ColorPicker

ColorPicker::ColorPicker() : Control("colorpicker") { A11y().role = "color picker"; }
ColorPicker::~ColorPicker() = default;

void ColorPicker::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("colorpicker.bg", Color::Hex(0xFFFFFFFF));
    bgHover_ = s.ColorOf("colorpicker.bg.hover", Color::Hex(0xFFF5F5F5));
    bgPressed_ = s.ColorOf("colorpicker.bg.pressed", Color::Hex(0xFFEDEDED));
    bgDisabled_ = s.ColorOf("colorpicker.bg.disabled", Color::Hex(0xFFF0F0F0));
    fg_ = s.ColorOf("colorpicker.fg", Color::Hex(0xFF1B1B1B));
    fgDisabled_ = s.ColorOf("colorpicker.fg.disabled", Color::Hex(0xFFBDBDBD));
    stroke_ = s.ColorOf("colorpicker.stroke", Color::Hex(0xFFD1D1D1));
    strokeHover_ = s.ColorOf("colorpicker.stroke.hover", Color::Hex(0xFF9E9E9E));
    focusRing_ = s.ColorOf("colorpicker.focus", Color::Hex(0xFF1B1B1B));
    radius_ = s.Number("colorpicker.radius", 4.f);
    padH_ = s.Number("colorpicker.padH", 8.f);
    minH_ = s.Number("colorpicker.minHeight", 32.f);
    swatch_ = s.Number("colorpicker.swatch", 20.f);
    gap_ = s.Number("colorpicker.swatch.gap", 10.f);
    spec_.family = L"Microsoft YaHei UI";
    spec_.size = s.Number("colorpicker.font.size", 13.f);
    spec_.lineHeight = s.Number("colorpicker.font.line", 18.f);
}

Size ColorPicker::Measure(const Size& available, Renderer*) {
    const float w = padH_ * 2.f + swatch_ + gap_ + 56.f;
    const float h = (std::min)(minH_, available.h > 0.f ? available.h : minH_);
    return Size{ (std::min)(w, available.w), h };
}

void ColorPicker::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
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

    Rect sw(rect_.x + padH_, rect_.CY() - swatch_ * 0.5f, swatch_, swatch_);
    dl.FillRound(sw, 3.f, dis ? Color(0.85f, 0.85f, 0.85f, 1.f) : color_);
    dl.StrokeRound(sw, 3.f, 1.f, Color::Hex(0x24000000));

    wchar_t buf[16];
    const Color& c = color_;
    swprintf_s(buf, L"#%02X%02X%02X", (int)(c.r * 255.f + 0.5f), (int)(c.g * 255.f + 0.5f),
               (int)(c.b * 255.f + 0.5f));
    uint32_t h = renderer.AddText(buf, spec_, rect_.R() - sw.R() - gap_ - padH_);
    Rect b = renderer.TextBounds(h);
    dl.Text(h, Rect(sw.R() + gap_, detail::CenterY(rect_, b.h), b.w, b.h),
            dis ? fgDisabled_ : fg_);
}

bool ColorPicker::FlyoutOpen() const { return flyout_ && flyout_->IsOpen(); }

void ColorPicker::OpenFlyout() {
    if (!flyout_) {
        flyout_ = std::make_unique<ColorFlyout>();
        flyout_->SetOwner(this);
        flyout_->SetOnPick([this](const Color& c) {
            color_ = c;
            if (onChange_) onChange_(c);
            Invalidate();
        });
        flyout_->SetOnClosed([this] {
            SetStateBit(ControlState::Focused, false);
            Invalidate();
        });
    }
    flyout_->SetAnchor(rect_);
    flyout_->SetColor(color_);
    flyout_->Open();
    SetStateBit(ControlState::Focused, true);
}

void ColorPicker::CloseFlyout() {
    if (flyout_) flyout_->Close();
    SetStateBit(ControlState::Focused, false);
}

void ColorPicker::OnPointerDown(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    if (!HitBounds().Contains(p)) return;
    if (FlyoutOpen()) CloseFlyout();
    else OpenFlyout();
}

void ColorPicker::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (FlyoutOpen()) CloseFlyout();
    else OpenFlyout();
}

} // namespace xgui
