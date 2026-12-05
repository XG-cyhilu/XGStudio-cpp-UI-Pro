// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Icon.h"

#include "xgui/Renderer.h"

#include "Support.h"

namespace xgui {

Icon::Icon() : Control("icon") {}

void Icon::SetGlyph(uint32_t codepoint) {
    glyph_.assign(1, (wchar_t)codepoint);
}

void Icon::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    color_ = s.ColorOf("color", Color::Hex(0xFF1B1B1B));
    size_ = s.Number("size", size_);
    family_ = s.TextOf("font", family_.c_str());
    fileRegular_ = s.TextOf("file.regular", fileRegular_.c_str());
    fileFilled_ = s.TextOf("file.filled", fileFilled_.c_str());
    if (family_.empty()) family_ = L"Segoe Fluent Icons";
}

Size Icon::Measure(const Size& available, Renderer* r) {
    (void)r;
    // 图标是方的：布局尺寸就是字号本身，不是 1.2 倍。
    // 给大了以后所有"按图标宽居中"的父控件都会算偏。
    float box = size_;
    return Size{ (std::min)(box, available.w), (std::min)(box, available.h) };
}

void Icon::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (glyph_.empty() || rect_.Empty()) return;

    // 官方图标字体（私有集合）优先；没有就按平台回落系统图标字体
    const std::wstring& reg = renderer.FamilyOfFile(fileRegular_);
    const std::wstring& fill = renderer.FamilyOfFile(fileFilled_);
    std::wstring fam;
    if (filled_) fam = fill.empty() ? reg : fill;
    else fam = reg.empty() ? fill : reg;
    if (fam.empty()) fam = detail::PickIconFont(renderer, family_);

    TextSpec spec;
    spec.family = fam;
    spec.size = size_;
    spec.weight = 400;
    spec.align = 0;

    uint32_t h = renderer.AddText(glyph_, spec, size_);
    Rect b = renderer.TextBounds(h);
    if (b.w <= 0.f) return;

    // 按字形实际 ink 居中。align=1 会让 DirectWrite 在 box 里再排一次，
    // 而图标 ink 只有约 0.75em，那一层居中就是"图标整体偏右"的来源。
    dl.Text(h, Rect(rect_.CX() - b.w * 0.5f, rect_.CY() - b.h * 0.5f, b.w, b.h), color_);
}

} // namespace xgui
