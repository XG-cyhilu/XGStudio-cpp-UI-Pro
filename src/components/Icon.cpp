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
    float box = size_ * 1.2f;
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
    spec.align = 1;

    uint32_t h = renderer.AddText(glyph_, spec, rect_.w);
    Rect b = renderer.TextBounds(h);
    if (b.w <= 0.f) return;

    // spec.align = 1，layout 宽度就是 rect_.w，横向已经居中
    dl.Text(h, Rect(rect_.x, detail::CenterY(rect_, b.h), rect_.w, b.h), color_);
}

} // namespace xgui
