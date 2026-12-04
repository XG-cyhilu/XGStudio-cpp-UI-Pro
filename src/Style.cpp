// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Style.h"

namespace xgui {

StyleSnapshot::StyleSnapshot(const Theme* theme, std::string prefix, uint32_t version)
    : prefix_(std::move(prefix)), version_(version) {
    if (!theme) return;
    // 借用主题的共享表：主题被销毁后快照仍然有效，且同版本只有一个表实例。
    const TokenTable& table = theme->ResolvedTable();
    table_ = std::shared_ptr<const TokenTable>(theme->cache_, &table);
}

const TokenValue* StyleSnapshot::Find(const std::string& key) const {
    if (!table_) return nullptr;

    if (!prefix_.empty()) {
        std::string full = prefix_;
        full.push_back('.');
        full += key;
        auto it = table_->find(full);
        if (it != table_->end()) return &it->second;
    }
    {
        std::string core = "core.";
        core += key;
        auto it = table_->find(core);
        if (it != table_->end()) return &it->second;
    }
    auto it = table_->find(key);
    return it != table_->end() ? &it->second : nullptr;
}

float StyleSnapshot::Number(const std::string& key, float fallback) const {
    const TokenValue* v = Find(key);
    if (!v) return fallback;
    if (v->type == TokenType::Number) return (float)v->number;
    if (v->type == TokenType::Bool) return v->boolean ? 1.f : 0.f;
    return fallback;
}

Color StyleSnapshot::ColorOf(const std::string& key, const Color& fallback) const {
    const TokenValue* v = Find(key);
    if (!v || v->type != TokenType::Color) return fallback;
    return v->color;
}

std::wstring StyleSnapshot::TextOf(const std::string& key, const wchar_t* fallback) const {
    const TokenValue* v = Find(key);
    if (!v || v->type != TokenType::Text) return fallback ? fallback : L"";
    return v->text;
}

bool StyleSnapshot::BoolOf(const std::string& key, bool fallback) const {
    const TokenValue* v = Find(key);
    if (!v || v->type != TokenType::Bool) return fallback;
    return v->boolean;
}

} // namespace xgui
