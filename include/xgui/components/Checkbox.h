// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Checkbox：20 方框 + 标签。支持 indeterminate（横杠）三态。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>

namespace xgui {

class Checkbox : public Control {
public:
    Checkbox();

    void SetLabel(std::wstring t) { label_ = std::move(t); }
    void SetChecked(bool on);
    bool Checked() const { return HasState(ControlState::Checked); }
    // 三态里的"半选"：优先级高于 Checked
    void SetIndeterminate(bool on) { indeterminate_ = on; checkM_.Jump(on ? 1.f : 0.f); Invalidate(); }
    bool Indeterminate() const { return indeterminate_; }
    void SetOnChange(std::function<void(bool)> cb) { onChange_ = std::move(cb); }

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnActivate() override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    bool Tick(float dt) override;

private:
    void Toggle();

    std::wstring label_;
    TextSpec spec_;
    bool indeterminate_ = false;
    // 勾选进度 0..1：方框填色、对勾描画都跟着它走
    Motion checkM_;
    std::function<void(bool)> onChange_;

    Color boxBg_, boxBgHover_, boxBgPressed_, boxBgChecked_, boxBgDisabled_;
    Color boxBorder_, boxBorderHover_, boxBorderDisabled_;
    Color checkColor_, labelColor_, labelDisabled_;
    Color focusRing_;
    float boxSize_ = 20.f;
    float gap_ = 8.f;
    float radius_ = 2.f;
};

} // namespace xgui
