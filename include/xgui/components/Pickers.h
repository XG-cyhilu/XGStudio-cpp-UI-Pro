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
