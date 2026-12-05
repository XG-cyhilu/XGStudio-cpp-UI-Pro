// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// AppBarButton / AppBarToggleButton / AppBarSeparator：命令条里那种"图标在上、标签在下"的按钮。
// 和普通 Button 的区别是布局轴：普通按钮是横排，这里是竖排，且有紧凑（只有图标）模式。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>

namespace xgui {

class AppBarButton : public Control {
public:
    AppBarButton();

    void SetGlyph(uint32_t codepoint, bool filled = false) {
        glyph_ = codepoint;
        glyphFilled_ = filled;
    }
    void SetLabel(std::wstring t) { label_ = std::move(t); }
    // 紧凑模式：只剩 40×40 的图标块，命令条空间不够时用
    void SetCompact(bool on) { compact_ = on; }
    void SetOnPress(std::function<void()> cb) { onPress_ = std::move(cb); }

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnActivate() override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

protected:
    void FirePress() { if (onPress_) onPress_(); }
    virtual bool IsCheckedVisual() const { return false; }

    std::wstring label_;
    uint32_t glyph_ = 0;
    bool glyphFilled_ = false;
    bool compact_ = false;
    std::function<void()> onPress_;

    Color bgRest_, bgHover_, bgPressed_, bgChecked_, bgCheckedHover_;
    Color fg_, fgDisabled_, fgChecked_, focusRing_;
    float radius_ = 4.f;
    float padH_ = 4.f;
    float minW_ = 64.f;
    float minH_ = 48.f;
    float iconSize_ = 16.f;
    float labelSize_ = 12.f;
    float gap_ = 4.f;
    TextSpec labelSpec_;
    std::wstring iconFileRegular_, iconFileFilled_;
};

class AppBarToggleButton : public AppBarButton {
public:
    AppBarToggleButton();
    bool Toggled() const { return HasState(ControlState::Checked); }
    void SetToggled(bool on) { SetStateBit(ControlState::Checked, on); }
    void SetOnToggle(std::function<void(bool)> cb) { onToggle_ = std::move(cb); }
    void OnActivate() override;

protected:
    bool IsCheckedVisual() const override { return Toggled(); }

private:
    std::function<void(bool)> onToggle_;
};

// 竖线。不交互，宽度 1 + 左右 4 的留白。
class AppBarSeparator : public Control {
public:
    AppBarSeparator();
    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    float thick_ = 1.f;
    float extent_ = 20.f;
    Color color_;
};

} // namespace xgui
