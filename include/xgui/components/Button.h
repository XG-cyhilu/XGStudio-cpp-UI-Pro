// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Button：primary / secondary / subtle / transparent 四种变体。
// 变体只覆盖差异 token，其余回落到 button.*。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>

namespace xgui {

class Button : public Control {
public:
    Button();

    void SetText(std::wstring t) { text_ = std::move(t); }
    void SetGlyph(uint32_t codepoint, bool filled = false) {
        glyph_ = codepoint;
        glyphFilled_ = filled;
    }
    void SetOnPress(std::function<void()> cb) { onPress_ = std::move(cb); }

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnActivate() override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

protected:
    void FirePress() { if (onPress_) onPress_(); }
    // 子类（ToggleButton / DropDownButton）在 OnStyleChanged 里改这些再走同一套 Paint
    virtual float ContentInsetRight() const { return 0.f; }

    std::wstring text_;
    uint32_t glyph_ = 0;
    bool glyphFilled_ = false;
    TextSpec spec_;
    std::function<void()> onPress_;

    // 解析后的样式
    Color bgRest_, bgHover_, bgPressed_, bgDisabled_;
    Color fg_, fgDisabled_, fgPressed_, stroke_, strokeHover_, strokeDisabled_, focusRing_;
    float radius_ = 4.f;
    float padH_ = 12.f;
    float minH_ = 32.f;
    float gap_ = 8.f;
    float iconSize_ = 16.f;
    std::wstring iconFileRegular_, iconFileFilled_;
};

} // namespace xgui
