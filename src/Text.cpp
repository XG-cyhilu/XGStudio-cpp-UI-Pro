// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 文本：DirectWrite 格式/布局缓存。句柄即索引，绘制时零字符串构造。

#include "xgui/Renderer.h"

#include <dwrite_1.h>

namespace xgui {

namespace {

std::wstring FormatKey(const TextSpec& s) {
    wchar_t buf[160];
    swprintf_s(buf, L"%s|%.2f|%d|%d|%.2f|%.2f|%d",
               s.family.c_str(), s.size, s.weight, s.wrap ? 1 : 0,
               s.lineHeight, s.letterSpacing, s.align);
    return buf;
}

} // namespace

IDWriteTextFormat* Renderer::Format(const TextSpec& spec) {
    std::wstring key = FormatKey(spec);
    auto it = formats_.find(key);
    if (it != formats_.end()) return it->second.Get();

    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite_->CreateTextFormat(spec.family.c_str(), nullptr,
                                         (DWRITE_FONT_WEIGHT)spec.weight,
                                         DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL,
                                         spec.size, L"", &fmt)))
        return nullptr;

    fmt->SetWordWrapping(spec.wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    switch (spec.align) {
    case 1: fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); break;
    case 2: fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING); break;
    default: fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); break;
    }
    if (spec.lineHeight > 0.f) {
        // 行高固定时基线取 0.75 行高，接近 Fluent 的行距观感
        fmt->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, spec.lineHeight,
                            spec.lineHeight * 0.75f);
    }

    auto& slot = formats_[key];
    slot = fmt;
    return slot.Get();
}

uint32_t Renderer::AddText(const std::wstring& text, const TextSpec& spec, float maxWidth) {
    wchar_t buf[192];
    swprintf_s(buf, L"%s|%.2f|%d|%d|%.2f|%.2f|%d|%.2f",
               spec.family.c_str(), spec.size, spec.weight, spec.wrap ? 1 : 0,
               spec.lineHeight, spec.letterSpacing, spec.align, maxWidth);
    std::wstring key(buf);
    key.push_back(L'\x1F');
    key.append(text);

    auto it = textIds_.find(key);
    if (it != textIds_.end()) return it->second;

    IDWriteTextFormat* fmt = Format(spec);
    if (!fmt) return 0xFFFFFFFFu;

    // 上限保护：文本频繁变化（比如 FPS 数字）时不至于把缓存撑爆
    if (layouts_.size() > 2048) {
        layouts_.clear();
        textIds_.clear();
        textKeys_.clear();
    }

    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_->CreateTextLayout(text.c_str(), (UINT32)text.size(), fmt,
                                         maxWidth, 1e6f, &layout)))
        return 0;
    if (spec.letterSpacing != 0.f) {
        Microsoft::WRL::ComPtr<IDWriteTextLayout1> l1;
        if (SUCCEEDED(layout.As(&l1)) && l1) {
            DWRITE_TEXT_RANGE range = { 0, (UINT32)text.size() };
            l1->SetCharacterSpacing(0.f, 0.f, spec.letterSpacing, range);
        }
    }

    uint32_t id = (uint32_t)textKeys_.size();
    textKeys_.push_back(key);
    layouts_[key] = layout;
    textIds_[key] = id;
    return id;
}

Rect Renderer::TextBounds(uint32_t handle) const {
    if (handle >= textKeys_.size()) return Rect();
    auto it = layouts_.find(textKeys_[handle]);
    if (it == layouts_.end()) return Rect();
    DWRITE_TEXT_METRICS m = {};
    it->second->GetMetrics(&m);
    return Rect(0.f, 0.f, m.widthIncludingTrailingWhitespace, m.height);
}

} // namespace xgui
