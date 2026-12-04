// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// IconSet：Fluent System Icons 的 name → 码位映射。Regular 与 Filled 两套各一张表。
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
    // 读 FluentSystemIcons-Filled.json。选中态用这一套。
    bool LoadJsonFilled(const std::wstring& path);

    bool Loaded() const { return loaded_; }
    bool LoadedFilled() const { return loadedFilled_; }
    size_t Count() const { return map_.size(); }
    size_t CountFilled() const { return filled_.size(); }

    // 名字两种写法都认：ic_fluent_add_24_regular / add_24_regular
    // filled 为 true 时查 Fill 套；查不到再回落到 Regular（免得一半图标消失）
    bool Glyph(const std::wstring& name, uint32_t* codepoint, bool filled = false) const;

private:
    std::unordered_map<std::wstring, uint32_t> map_;
    std::unordered_map<std::wstring, uint32_t> filled_;
    bool loaded_ = false;
    bool loadedFilled_ = false;
};

} // namespace xgui
