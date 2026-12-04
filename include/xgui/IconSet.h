// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// IconSet：Fluent System Icons 的 name → 码位映射。
// 只做查表，不搬字体文件；字体由 Renderer::LoadFontFile 挂私有集合。

#pragma once

#include "xgui/Export.h"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace xgui {

class IconSet {
public:
    // 读官方 FluentSystemIcons-Regular.json（扁平 name→codepoint）
    bool LoadJson(const std::wstring& path);
    bool Loaded() const { return loaded_; }
    size_t Count() const { return map_.size(); }

    // 名字两种写法都认：ic_fluent_add_24_regular 或 add_24_regular
    bool Glyph(const std::wstring& name, uint32_t* codepoint) const;

private:
    std::unordered_map<std::wstring, uint32_t> map_;
    bool loaded_ = false;
};

} // namespace xgui
