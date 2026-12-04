// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Tag：标签。可选中、可带关闭字形；底色按状态切换（rest / hover / selected）。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <string>

namespace xgui {

class Tag : public Control {
public:
    Tag();

    void SetText(std::wstring t) { text_ = std::move(t); }
    const std::wstring& Content() const { return text_; }

    void SetDismissible(bool on) { dismissible_ = on; }
    bool Dismissible() const { return dismissible_; }
    void SetDismissGlyph(uint32_t cp) { dismissGlyph_.assign(1, (wchar_t)cp); }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

private:
    std::wstring text_;
    std::wstring dismissGlyph_;
    bool dismissible_ = false;
    TextSpec spec_;
    Color bg_, bgHover_, bgSelected_, fg_, fgOnSelected_;
    float radius_ = 4.f;
    float padH_ = 6.f;
    float gap_ = 4.f;
    float glyphSize_ = 10.f;
};

} // namespace xgui
