// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// JSON 是扁平表，{} 里全是 "name": number，手工扫一遍就够，不引 JSON 库。

#include "xgui/IconSet.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace xgui {

namespace {

std::wstring Widen(const std::string& s) {
    std::wstring w;
    w.reserve(s.size());
    for (unsigned char c : s) w.push_back((wchar_t)c);
    return w;
}

// 扁平 JSON：{} 里全是 "name": number，手工扫一遍就够
bool ParseInto(std::unordered_map<std::wstring, uint32_t>& map, const std::wstring& path) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;

    std::string data;
    {
        char buf[8192];
        size_t n = 0;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) data.append(buf, n);
    }
    fclose(f);
    if (data.empty()) return false;

    map.clear();
    const size_t len = data.size();
    size_t i = 0;
    while (i < len) {
        if (data[i] != '"') { ++i; continue; }
        size_t ks = ++i;
        while (i < len && data[i] != '"') ++i;
        if (i >= len) break;
        std::string key = data.substr(ks, i - ks);
        ++i;                                    // 越过结尾引号
        while (i < len && (data[i] == ' ' || data[i] == ':')) ++i;
        uint32_t value = 0;
        size_t ds = i;
        while (i < len && data[i] >= '0' && data[i] <= '9') {
            value = value * 10 + (uint32_t)(data[i] - '0');
            ++i;
        }
        if (i > ds) map[Widen(key)] = value;
    }
    return !map.empty();
}

} // namespace

bool IconSet::LoadJson(const std::wstring& path) {
    loaded_ = ParseInto(map_, path);
    return loaded_;
}

bool IconSet::LoadJsonFilled(const std::wstring& path) {
    loadedFilled_ = ParseInto(filled_, path);
    return loadedFilled_;
}

namespace {

bool Lookup(const std::unordered_map<std::wstring, uint32_t>& map, const std::wstring& name,
            uint32_t* codepoint) {
    if (map.empty()) return false;
    auto hit = [&](const std::wstring& k) {
        auto it = map.find(k);
        if (it == map.end()) return false;
        *codepoint = it->second;
        return true;
    };

    if (hit(name)) return true;
    if (hit(L"ic_fluent_" + name)) return true;
    // 去掉 ic_fluent_ 前缀再试一次
    const std::wstring prefix = L"ic_fluent_";
    if (name.rfind(prefix, 0) == 0 && hit(name.substr(prefix.size()))) return true;
    return false;
}

} // namespace

bool IconSet::Glyph(const std::wstring& name, uint32_t* codepoint, bool filled) const {
    if (!codepoint) return false;
    if (filled && Lookup(filled_, name, codepoint)) return true;
    return Lookup(map_, name, codepoint);
}

const std::vector<std::wstring>& IconSet::Names() const {
    if (namesBuilt_) return names_;
    namesBuilt_ = true;
    names_.reserve(map_.size());
    for (const auto& kv : map_) names_.push_back(kv.first);
    // 名字排序：图标画廊按字母序排，每次打开位置都一样
    std::sort(names_.begin(), names_.end());
    return names_;
}

} // namespace xgui
