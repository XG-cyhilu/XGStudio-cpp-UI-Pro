// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// TimePicker：一条 32 高的字段，点开弹两列滚动选择器（时 / 分）。
// 之后还会在这里加 DatePicker，两者共用同一套字段外观与浮层节奏。

#pragma once

#include "xgui/Control.h"
#include "xgui/Popup.h"
#include "xgui/Renderer.h"

#include <functional>
#include <memory>
#include <string>

namespace xgui {

// 两列：左小时 0~23，右分钟 0~59（步进 5）。每列 7 行窗口，上下按钮翻页。
class TimeFlyout : public Popup {
public:
    TimeFlyout();

    void SetValue(int hour, int minute);
    void SetGlyphs(uint32_t up, uint32_t down) { upCp_ = up; downCp_ = down; }
    void SetOnPick(std::function<void(int, int)> cb) { onPick_ = std::move(cb); }

    Size MeasurePopup(Renderer* r, const Rect& client) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    void OnPointerDown(const Point& p) override;
    bool PopupKey(int vk) override;

private:
    void ScrollTo(int& top, int value, int count);
    void LayoutColumns();
    void Pick(int hour, int minute);

    int hour_ = 9, minute_ = 30;
    int hourTop_ = 0, minuteTop_ = 0;

    // 布局缓存（Paint 里算，OnPointerDown 里用）
    Rect hourList_, minuteList_, hourUp_, hourDown_, minuteUp_, minuteDown_;

    float rowH_ = 26.f, colW_ = 60.f, arrowH_ = 20.f, pad_ = 8.f;
    Color cardBg_, cardStroke_, rowHot_, rowSel_, fg_, fgMuted_, accent_;

    uint32_t upCp_ = 0, downCp_ = 0;
    std::function<void(int, int)> onPick_;
};

// 日历浮层：月份导航 + 6 行日期网格，点日期即选中并关闭。
class CalendarFlyout : public Popup {
public:
    CalendarFlyout();

    void SetDate(int year, int month, int day);
    int Year() const { return year_; }
    int Month() const { return month_; }
    int Day() const { return day_; }
    void SetGlyphs(uint32_t prev, uint32_t next) { prevCp_ = prev; nextCp_ = next; }
    void SetOnPick(std::function<void(int, int, int)> cb) { onPick_ = std::move(cb); }

    Size MeasurePopup(Renderer* r, const Rect& client) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    void OnPointerDown(const Point& p) override;
    bool PopupKey(int vk) override;

    static int DaysIn(int year, int month);

private:
    void LayoutGrid();
    void ShiftMonth(int delta);
    void ClampDay();
    static int WeekdayOf(int year, int month, int day);

    int year_ = 2026, month_ = 12, day_ = 4;
    int viewYear_ = 2026, viewMonth_ = 12;   // 正在翻看的月份，可能和选中值不同

    Rect prevBtn_, nextBtn_, grid_;
    float cell_ = 32.f, headH_ = 36.f, weekH_ = 22.f, pad_ = 10.f;

    Color cardBg_, cardStroke_, fg_, fgMuted_, selBg_, selFg_, todayStroke_, hotBg_;
    uint32_t prevCp_ = 0, nextCp_ = 0;
    std::function<void(int, int, int)> onPick_;
};

class DatePicker : public Control {
public:
    DatePicker();
    ~DatePicker() override;

    void SetDate(int year, int month, int day);
    int Year() const { return year_; }
    int Month() const { return month_; }
    int Day() const { return day_; }
    std::wstring Text() const;
    void SetGlyph(uint32_t calendar) { calendar_ = calendar; }
    void SetOnChange(std::function<void(int, int, int)> cb) { onChange_ = std::move(cb); }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 0; }
    void OnPointerDown(const Point& p) override;
    void OnActivate() override;
    void OnKeyDown(int vk) override;

    void OpenFlyout();
    void CloseFlyout();
    bool FlyoutOpen() const;

private:
    int year_ = 2026, month_ = 12, day_ = 4;
    uint32_t calendar_ = 0;

    std::unique_ptr<CalendarFlyout> flyout_;

    Color bg_, bgHover_, bgPressed_, bgDisabled_, fg_, fgMuted_, fgDisabled_, stroke_, strokeHover_, focusRing_;
    float radius_ = 4.f, padH_ = 12.f, minH_ = 32.f, gap_ = 8.f, iconSize_ = 16.f;
    TextSpec spec_;
    std::wstring iconFileRegular_, iconFileFilled_;

    std::function<void(int, int, int)> onChange_;
};

// 色板浮层：当前色预览 + 8×6 预设格，点色块即选中并关闭。
class ColorFlyout : public Popup {
public:
    ColorFlyout();

    void SetColor(const Color& c) { color_ = c; }
    Color Current() const { return color_; }
    void SetOnPick(std::function<void(const Color&)> cb) { onPick_ = std::move(cb); }

    Size MeasurePopup(Renderer* r, const Rect& client) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    void OnPointerDown(const Point& p) override;

private:
    void BuildPalette();
    static Color Hsl(float h, float s, float l);
    Rect SwatchAt(int row, int col) const;

    Color color_ = Color::Hex(0xFF0F6CBD);
    std::vector<Color> palette_;
    Rect grid_;
    float cell_ = 20.f, gap_ = 4.f, pad_ = 10.f, headH_ = 30.f;

    Color cardBg_, cardStroke_, fg_, selRing_;
    std::function<void(const Color&)> onPick_;
};

class ColorPicker : public Control {
public:
    ColorPicker();
    ~ColorPicker() override;

    void SetColor(const Color& c) { color_ = c; Invalidate(); }
    Color Current() const { return color_; }
    void SetOnChange(std::function<void(const Color&)> cb) { onChange_ = std::move(cb); }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 0; }
    void OnPointerDown(const Point& p) override;
    void OnActivate() override;

    void OpenFlyout();
    void CloseFlyout();
    bool FlyoutOpen() const;

private:
    Color color_ = Color::Hex(0xFF0F6CBD);
    std::unique_ptr<ColorFlyout> flyout_;

    Color bg_, bgHover_, bgPressed_, bgDisabled_, fg_, fgDisabled_, stroke_, strokeHover_, focusRing_;
    float radius_ = 4.f, padH_ = 8.f, minH_ = 32.f, swatch_ = 20.f, gap_ = 10.f;
    TextSpec spec_;

    std::function<void(const Color&)> onChange_;
};

class TimePicker : public Control {
public:
    TimePicker();
    ~TimePicker() override;

    void SetTime(int hour, int minute);
    int Hour() const { return hour_; }
    int Minute() const { return minute_; }
    std::wstring Text() const { return fmt(); }
    void SetGlyph(uint32_t clock) { clock_ = clock; }
    void SetOnChange(std::function<void(int, int)> cb) { onChange_ = std::move(cb); }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 0; }
    void OnPointerDown(const Point& p) override;
    void OnActivate() override;
    void OnKeyDown(int vk) override;
    bool Tick(float dt) override;

    void OpenFlyout();
    void CloseFlyout();
    bool FlyoutOpen() const;

private:
    std::wstring fmt() const;
    void Step(int dir);

    int hour_ = 9, minute_ = 30;
    uint32_t clock_ = 0, upCp_ = 0, downCp_ = 0;

    std::unique_ptr<TimeFlyout> flyout_;

    Color bg_, bgHover_, bgPressed_, bgDisabled_, fg_, fgDisabled_, stroke_, strokeHover_, focusRing_;
    float radius_ = 4.f, padH_ = 12.f, minH_ = 32.f, gap_ = 8.f, iconSize_ = 16.f;
    TextSpec spec_;
    std::wstring iconFileRegular_, iconFileFilled_;

    std::function<void(int, int)> onChange_;
};

} // namespace xgui
