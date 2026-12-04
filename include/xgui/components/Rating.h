// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Rating：五颗星。悬停预览到鼠标所指，点击落定。
// 星形码位由 token 提供；没给就用 Unicode ★ / ☆，不依赖图标字体。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>

namespace xgui {

class Rating : public Control {
public:
    Rating();

    void SetMax(int n) { max_ = n > 0 ? n : 5; }
    int Max() const { return max_; }
    void SetValue(int v);
    int Value() const { return value_; }
    // 图标字体码位（0 = 用 Unicode 星星）
    void SetGlyphs(uint32_t on, uint32_t off) { glyphOn_ = on; glyphOff_ = off; }
    void SetOnChange(std::function<void(int)> cb) { onChange_ = std::move(cb); }

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnActivate() override {}

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    int IndexAt(float x) const;

    int value_ = 0;
    int hover_ = 0;       // 悬停预览值，0 = 无
    int max_ = 5;
    uint32_t glyphOn_ = 0, glyphOff_ = 0;
    std::function<void(int)> onChange_;

    Color starOn_, starOnHover_, starOff_, starOffHover_, starDisabled_;
    float starSize_ = 20.f;
    float gap_ = 6.f;
    std::wstring iconFileRegular_, iconFileFilled_;
};

} // namespace xgui
