// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// RatingControl：五颗星。悬停预览、点同一颗取消、键盘可调。
// 星形走图标字体（star_24_regular / star_24_filled），不自己拼多边形。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>

namespace xgui {

class RatingControl : public Control {
public:
    RatingControl();

    void SetMaxRating(int n);
    int MaxRating() const { return stars_; }
    void SetValue(int v);          // 0..MaxRating
    int Value() const { return value_; }
    // 点已选中的那颗是否清零（Fluent 默认开）
    void SetClearEnabled(bool on) { clearEnabled_ = on; }
    void SetOnChanged(std::function<void(int)> cb) { onChanged_ = std::move(cb); }

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnPointerMove(const Point& p) override;
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnKeyDown(int vk) override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    Rect DamageBounds(const Renderer& renderer) const override;

private:
    int IndexAt(const Point& p) const;   // 1-based，未命中返回 -1
    void Apply(int v);

    int stars_ = 5;
    int value_ = 0;
    int hover_ = -1;     // 1-based 预览位置，-1 表示没悬停
    bool clearEnabled_ = true;
    bool dragging_ = false;
    std::function<void(int)> onChanged_;

    float starSize_ = 24.f;
    float gap_ = 8.f;
    uint32_t glyphEmpty_ = 63248;   // star_24_regular
    uint32_t glyphFull_ = 63257;    // star_24_filled
    Color colorEmpty_, colorFull_, colorHover_, colorDisabled_, focusRing_;
    std::wstring iconFileRegular_, iconFileFilled_;
};

} // namespace xgui
