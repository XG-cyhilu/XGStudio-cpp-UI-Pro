// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 文本：DirectWrite 格式/布局缓存。句柄即索引，绘制时零字符串构造。

#include "xgui/Renderer.h"

#include <dwrite_1.h>
#include <dwrite_3.h>

namespace xgui {

bool Renderer::LoadFontFile(const std::wstring& path) {
    if (!dwrite_) return false;

    Microsoft::WRL::ComPtr<IDWriteFactory5> f5;
    if (FAILED(dwrite_.As(&f5)) || !f5) return false;

    Microsoft::WRL::ComPtr<IDWriteFontSetBuilder1> builder;
    if (FAILED(f5->CreateFontSetBuilder(&builder)) || !builder) return false;

    // builder1 只吃 IDWriteFontFile*，路径版在 builder2 上，这里自己开文件引用
    Microsoft::WRL::ComPtr<IDWriteFontFile> file;
    if (FAILED(f5->CreateFontFileReference(path.c_str(), nullptr, &file))) return false;
    if (FAILED(builder->AddFontFile(file.Get())) || !builder) return false;

    Microsoft::WRL::ComPtr<IDWriteFontSet> set;
    if (FAILED(builder->CreateFontSet(&set)) || !set) return false;

    Microsoft::WRL::ComPtr<IDWriteFontCollection1> coll1;
    if (FAILED(f5->CreateFontCollectionFromFontSet(set.Get(), &coll1)) || !coll1) return false;

    // 族名由字体自己给，不猜
    std::wstring family;
    Microsoft::WRL::ComPtr<IDWriteFontFamily> fam;
    if (SUCCEEDED(coll1->GetFontFamily(0, &fam)) && fam) {
        Microsoft::WRL::ComPtr<IDWriteLocalizedStrings> names;
        if (SUCCEEDED(fam->GetFamilyNames(&names)) && names) {
            UINT32 index = 0, len = 0;
            BOOL exists = FALSE;
            names->FindLocaleName(L"en-us", &index, &exists);
            if (!exists) index = 0;
            if (SUCCEEDED(names->GetStringLength(index, &len)) && len < 128) {
                wchar_t buf[128] = {};
                if (SUCCEEDED(names->GetString(index, buf, len + 1))) family = buf;
            }
        }
    }
    if (family.empty()) return false;

    // 同一个文件重复挂：直接覆盖，避免集合越堆越多
    fontFileFamilies_[path] = family;
    for (PrivateFont& pf : privateFonts_) {
        if (pf.family == family) {
            pf.coll = coll1;
            privateFamily_ = family;
            formats_.clear();
            return true;
        }
    }
    privateFonts_.push_back(PrivateFont{ family, coll1 });
    privateFamily_ = family;
    formats_.clear();   // 族名可能撞上系统字体，缓存必须重来
    return true;
}

const std::wstring& Renderer::FamilyOfFile(const std::wstring& path) const {
    static const std::wstring kEmpty;
    auto it = fontFileFamilies_.find(path);
    return it == fontFileFamilies_.end() ? kEmpty : it->second;
}

bool Renderer::IsPrivateFamily(const std::wstring& family) const {
    for (const PrivateFont& pf : privateFonts_)
        if (pf.family == family) return true;
    return false;
}

namespace {

// 文本长度不靠 DWRITE_TEXT_METRICS（它没有 length 字段），
// 从缓存的 key 里剖：格式描述 + '\x1F' + 正文。
int TextLenOfKey(const std::wstring& key) {
    size_t p = key.find(L'\x1F');
    if (p == std::wstring::npos) return 0;
    return (int)(key.size() - p - 1);
}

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

    // 私有字体集合命中时才传它，其余走系统集合
    IDWriteFontCollection* coll = nullptr;
    for (const PrivateFont& pf : privateFonts_) {
        if (pf.family == spec.family) { coll = pf.coll.Get(); break; }
    }

    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite_->CreateTextFormat(spec.family.c_str(), coll,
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
        // 行高固定时，基线按字体自身的 ascent/descent 算，让字形在行盒里居中。
        // 兜底才是 0.75 行高（图标字体、字体族名查不到的情况下）。
        float baseline = spec.lineHeight * 0.75f;
        IDWriteFontCollection* fc = coll;
        if (!fc) {
            if (!systemColl_) dwrite_->GetSystemFontCollection(&systemColl_);
            fc = systemColl_.Get();
        }
        if (fc) {
            UINT32 idx = 0;
            BOOL exists = FALSE;
            if (FAILED(fc->FindFamilyName(spec.family.c_str(), &idx, &exists)) || !exists)
                idx = 0, exists = FALSE;
            Microsoft::WRL::ComPtr<IDWriteFontFamily> family;
            if (SUCCEEDED(fc->GetFontFamily(idx, &family))) {
                Microsoft::WRL::ComPtr<IDWriteFont> font;
                if (SUCCEEDED(family->GetFirstMatchingFont((DWRITE_FONT_WEIGHT)spec.weight,
                                                           DWRITE_FONT_STRETCH_NORMAL,
                                                           DWRITE_FONT_STYLE_NORMAL, &font))) {
                    DWRITE_FONT_METRICS fm = {};
                    font->GetMetrics(&fm);
                    if (fm.designUnitsPerEm) {
                        float k = spec.size / (float)fm.designUnitsPerEm;
                        float asc = fm.ascent * k, desc = fm.descent * k;
                        if (asc > 0.f && asc + desc < spec.lineHeight - 1.f)
                            baseline = asc + (spec.lineHeight - asc - desc) * 0.5f;
                    }
                }
            }
        }
        fmt->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, spec.lineHeight, baseline);
    }

    auto& slot = formats_[key];
    slot = fmt;
    return slot.Get();
}

uint32_t Renderer::AddText(const std::wstring& text, const TextSpec& spec, float maxWidth) {
    wchar_t buf[192];
    swprintf_s(buf, L"%s|%.2f|%d|%d|%.2f|%.2f|%d|%.2f|%d",
               spec.family.c_str(), spec.size, spec.weight, spec.wrap ? 1 : 0,
               spec.lineHeight, spec.letterSpacing, spec.align, maxWidth, spec.ellipsis ? 1 : 0);
    std::wstring key(buf);
    key.push_back(L'\x1F');
    key.append(text);

    auto it = textIds_.find(key);
    if (it != textIds_.end()) return it->second;

    IDWriteTextFormat* fmt = Format(spec);
    if (!fmt) return 0xFFFFFFFFu;

    // 上限保护：文本频繁变化（比如 FPS 数字）时不至于把缓存撑爆。
    // 门槛给高一点——清一次就是下一帧所有文本重新 CreateTextLayout，
    // 那是几十毫秒的尖峰，比多占几 MB 严重得多。
    if (layouts_.size() > 8192) {
        layouts_.clear();
        textIds_.clear();
        textKeys_.clear();
        ++textEpoch_;
    }

    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_->CreateTextLayout(text.c_str(), (UINT32)text.size(), fmt,
                                         maxWidth, 1e6f, &layout)))
        return 0;
    if (spec.ellipsis) {
        // 单行省略：DirectWrite 的 trimming 只在"放不下"时生效，
        // 正好对上 TextBlock 的 TextTrimming=CharacterEllipsis
        Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
        if (SUCCEEDED(dwrite_->CreateEllipsisTrimmingSign(fmt, &sign))) {
            DWRITE_TRIMMING tr = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            layout->SetTrimming(&tr, sign.Get());
        }
    }
    if (spec.letterSpacing != 0.f) {
        Microsoft::WRL::ComPtr<IDWriteTextLayout1> l1;
        if (SUCCEEDED(layout.As(&l1)) && l1) {
            DWRITE_TEXT_RANGE range = { 0, (UINT32)text.size() };
            l1->SetCharacterSpacing(0.f, 0.f, spec.letterSpacing, range);
        }
    }

    // 句柄从 1 起编号：0 被各家控件当成"没有文字"，第一段文字要是拿到 0 就整段不画。
    uint32_t id = (uint32_t)textKeys_.size() + 1;
    textKeys_.push_back(key);
    layouts_[key] = layout;
    textIds_[key] = id;
    return id;
}

IDWriteTextLayout* Renderer::LayoutOf(uint32_t handle) const {
    if (handle == 0 || handle > textKeys_.size()) return nullptr;
    auto it = layouts_.find(textKeys_[handle - 1]);
    return it == layouts_.end() ? nullptr : it->second.Get();
}

bool Renderer::HasFontFamily(const wchar_t* family) const {
    if (!dwrite_ || !family) return false;
    IDWriteFontCollection* collection = nullptr;
    if (FAILED(dwrite_->GetSystemFontCollection(&collection, FALSE)) || !collection) return false;
    UINT32 index = 0;
    BOOL exists = FALSE;
    collection->FindFamilyName(family, &index, &exists);
    collection->Release();
    return exists != FALSE;
}

Rect Renderer::TextBounds(uint32_t handle) const {
    if (handle == 0 || handle > textKeys_.size()) return Rect();
    auto it = layouts_.find(textKeys_[handle - 1]);
    if (it == layouts_.end()) return Rect();
    DWRITE_TEXT_METRICS m = {};
    it->second->GetMetrics(&m);

    // width / widthIncludingTrailingWhitespace 都是 layout 宽（= AddText 传进来的 maxWidth），
    // 不是文字本身占多宽。居中/右对齐时按它当内容宽会把图标整块推偏。
    // 单行文本用 caret 两端之差求真实推进宽度。
    float w = m.widthIncludingTrailingWhitespace;
    if (m.lineCount == 1) {
        const UINT32 len = (UINT32)TextLenOfKey(textKeys_[handle - 1]);
        if (len == 0) {
            w = 0.f;
        } else {
            DWRITE_HIT_TEST_METRICS hm = {};
            float px = 0.f, py = 0.f;
            if (SUCCEEDED(it->second->HitTestTextPosition(len - 1, TRUE, &px, &py, &hm)))
                w = px - m.left;   // px 含对齐产生的左偏移，减掉才是文字本身宽度
        }
    }
    return Rect(0.f, 0.f, w, m.height);
}

float Renderer::TextCaretX(uint32_t handle, int index) const {
    if (handle == 0 || handle > textKeys_.size()) return 0.f;
    auto it = layouts_.find(textKeys_[handle - 1]);
    if (it == layouts_.end() || !it->second) return 0.f;

    DWRITE_TEXT_METRICS tm = {};
    it->second->GetMetrics(&tm);
    UINT32 len = (UINT32)TextLenOfKey(textKeys_[handle - 1]);
    float base = tm.left;
    if (len == 0) return base;
    if (index <= 0) return base;

    DWRITE_HIT_TEST_METRICS hm = {};
    float px = 0.f, py = 0.f;
    if (index >= (int)len) {
        // trailing=TRUE 时 px 已经是最后一个字符的右缘，再 + width 会整整多出一个字宽，
        // 表现就是"光标永远偏右一格"。
        it->second->HitTestTextPosition(len - 1, TRUE, &px, &py, &hm);
        return base + px;
    }
    it->second->HitTestTextPosition((UINT32)index, FALSE, &px, &py, &hm);
    return base + px;
}

int Renderer::TextIndexAt(uint32_t handle, float x) const {
    if (handle == 0 || handle > textKeys_.size()) return 0;
    auto it = layouts_.find(textKeys_[handle - 1]);
    if (it == layouts_.end() || !it->second) return 0;

    DWRITE_TEXT_METRICS tm = {};
    it->second->GetMetrics(&tm);
    int len = TextLenOfKey(textKeys_[handle - 1]);

    BOOL trailing = FALSE, inside = FALSE;
    DWRITE_HIT_TEST_METRICS hm = {};
    it->second->HitTestPoint(x - tm.left, 1.f, &trailing, &inside, &hm);
    int idx = (int)hm.textPosition + (trailing ? 1 : 0);
    return idx < 0 ? 0 : (idx > len ? len : idx);
}

} // namespace xgui
