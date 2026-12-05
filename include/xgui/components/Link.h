// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Link：超链接文本。悬停变浅、出现下划线，点击回调。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>

namespace xgui {

class Link : public Control {
public:
    Link();

    void SetText(std::wstring t) { text_ = std::move(t); }
    void SetOnPress(std::function<void()> cb) { onPress_ = std::move(cb); }
    // 访问过的链接换成紫色（Fluent 的 visited 语义）
    void SetVisited(bool on) { visited_ = on; }
    // 前缀图标（HyperlinkButton 允许带图标）
    void SetGlyph(uint32_t codepoint) { glyph_ = codepoint; }
    void SetFontSize(float px) { spec_.size = px; }

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnActivate() override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    std::wstring text_;
    TextSpec spec_;
    std::function<void()> onPress_;

    Color fg_, fgHover_, fgVisited_, fgDisabled_, focusRing_;
    float underline_ = 1.f;
    bool visited_ = false;
    uint32_t glyph_ = 0;
    float iconSize_ = 16.f;
    float gap_ = 6.f;
    float padH_ = 0.f;
    float radius_ = 2.f;
    std::wstring iconFile_;
};

} // namespace xgui
