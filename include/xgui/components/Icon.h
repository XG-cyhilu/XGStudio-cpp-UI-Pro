// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Icon：字形来自系统自带图标字体（Segoe Fluent Icons / Segoe MDL2 Assets），
// 不引第三方资源；字体名与字号都是 token。字形族缺字时自动回落。

#pragma once

#include "xgui/Control.h"

#include <string>

namespace xgui {

class Icon : public Control {
public:
    Icon();

    void SetGlyph(uint32_t codepoint);          // 单个码位，例如 0xE710
    void SetGlyphText(std::wstring glyphs) { glyph_ = std::move(glyphs); }
    const std::wstring& GlyphText() const { return glyph_; }

    void SetSize(float px) { size_ = px; }
    float SizePx() const { return size_; }
    // 单独指定颜色（默认走 icon.color token）
    void SetColor(const Color& c) { color_ = c; }

    // 实心版。Fluent 用它在选中态和需要视觉重量的小图标上；
    // 没有加载 Filled 字体时自动回落 Regular，不会变成豆腐块。
    void SetFilled(bool on) { filled_ = on; }
    bool Filled() const { return filled_; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    std::wstring glyph_;
    float size_ = 16.f;
    bool filled_ = false;
    Color color_;
    std::wstring family_;        // 首选族（缺字体时由渲染器查询后回落）
    std::wstring fileRegular_ = L"icons.ttf";
    std::wstring fileFilled_ = L"icons-filled.ttf";
};

} // namespace xgui
