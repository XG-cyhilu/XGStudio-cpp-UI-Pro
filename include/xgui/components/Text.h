// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Text：一段文字。字号/字重/颜色全部来自 token，调用点只给内容。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"
#include "xgui/Typography.h"

#include <string>

namespace xgui {

class Text : public Control {
public:
    Text();

    void SetText(std::wstring t) { text_ = std::move(t); }
    const std::wstring& Content() const { return text_; }

    // 语义色：primary / secondary / disabled（disabled 由状态位触发）
    void SetSecondary(bool on) { secondary_ = on; }
    bool Secondary() const { return secondary_; }

    // 字体阶梯角色。字号/行高/字重走 type.<role> token，缺省用内建 ramp。
    void SetRole(TypeRole role) { role_ = role; fontFromToken_ = true; ApplyRole(); }
    TypeRole Role() const { return role_; }

    void SetWrap(bool on) { spec_.wrap = on; }
    // 单行超出时用 … 收尾（对应 WinUI 的 TextTrimming=CharacterEllipsis）
    void SetEllipsis(bool on) { spec_.ellipsis = on; }
    void SetAlign(int align) { spec_.align = align; }   // 0 left / 1 center / 2 right
    void SetMaxWidth(float w) { maxWidth_ = w; }
    void SetSpec(const TextSpec& s) { spec_ = s; fontFromToken_ = false; }
    TextSpec& Spec() { return spec_; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    void ApplyRole();

    std::wstring text_;
    TextSpec spec_;
    TypeRole role_ = TypeRole::Body1;
    float maxWidth_ = 0.f;      // 0 = 不限制（wrap 时用可用宽度）
    bool secondary_ = false;
    bool fontFromToken_ = true;
    Color cPrimary_, cSecondary_, cDisabled_;
};

} // namespace xgui
