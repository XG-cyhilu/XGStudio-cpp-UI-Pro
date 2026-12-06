// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 主题仓库：所有设计值的唯一来源，三级级联 预设(Preset) < xml(Xml) < 代码(Code)。
// 核心不内置任何设计值，缺值时由调用点给出自己的默认值。

#pragma once

#include "xgui/Export.h"
#include "xgui/Types.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace xgui {

enum class TokenType : uint8_t {
    Unknown = 0,
    Number,
    Color,
    Text,
    Bool,
};

// 数值越大优先级越高。
enum class Origin : uint8_t {
    None = 0,     // 无值
    Preset = 1,   // 设计语言预设包
    Xml = 2,      // 外部 xml 文件
    Code = 3,     // 代码里显式声明（相当于 CSS 的 !important）
};

struct TokenValue {
    TokenType type = TokenType::Unknown;
    double number = 0.0;
    bool boolean = false;
    Color color;
    std::wstring text;
};

// 已解析好的扁平表。同一个版本内被所有 StyleSnapshot 共享，只读。
using TokenTable = std::unordered_map<std::string, TokenValue>;

class Theme {
public:
    using WarnFn = std::function<void(const std::string&)>;

    Theme();
    ~Theme();

    Theme(const Theme&) = delete;
    Theme& operator=(const Theme&) = delete;

    // ---- 声明（写入）----
    void SetNumber(const char* name, double v, Origin o);
    void SetColor(const char* name, const Color& c, Origin o);
    void SetText(const char* name, const wchar_t* v, Origin o);
    void SetBool(const char* name, bool v, Origin o);
    // 把另一份主题的某个来源整体并入（预设包套预设包用）。
    void MergeFrom(const Theme& other, Origin from, Origin to);

    // ---- 读取（无值返回 false，让上层用自己的默认值）----
    bool GetNumber(const std::string& name, float* out) const;
    bool GetColor(const std::string& name, Color* out) const;
    bool GetText(const std::string& name, std::wstring* out) const;
    bool GetBool(const std::string& name, bool* out) const;

    float Number(const std::string& name, float fallback) const;
    Color ColorOf(const std::string& name, const Color& fallback) const;
    std::wstring TextOf(const std::string& name, const wchar_t* fallback) const;
    bool BoolOf(const std::string& name, bool fallback) const;

    bool Has(const std::string& name) const;
    Origin OriginOf(const std::string& name) const;
    size_t Count() const { return slots_.size(); }

    // ---- 深浅 ----
    // xml 里可以写 <dark> 块放深色专用值：切到深色时它盖住浅色 xml，切回来自动失效。
    // 预设层（Origin::Preset）不参与这个开关，深浅两套预设由调用方自己重铺。
    void SetDark(bool dark);
    bool Dark() const { return dark_; }

    // ---- xml 层 ----
    // utf8 文本。replace=true 会先清空旧的 xml 层。
    bool LoadXml(const std::string& utf8, std::string* err = nullptr, bool replace = true);
    bool LoadXmlFile(const wchar_t* path, std::string* err = nullptr);
    // 热重载：重新读取上次的文件并重新解析，仅重新应用 xml 层。
    bool ReloadXml(std::string* err = nullptr);
    bool HasXmlSource() const { return !xmlPath_.empty(); }
    const std::wstring& XmlSource() const { return xmlPath_; }
    void ClearXml();

    // ---- 变更通知 ----
    // 任何有效变更都会让版本 +1，控件据此懒重建样式快照。
    uint32_t Version() const { return version_; }
    void SetWarnHandler(WarnFn fn) { warn_ = std::move(fn); }

    // ---- 调试 ----
    void ForEach(const std::function<void(const std::string&, Origin, const TokenValue&)>& fn) const;
    const TokenTable& Table() const;

private:
    struct Slot {
        // 每个来源一份值，互不覆盖，取值时取最高优先级的那份。
        TokenValue value[4];   // 下标即 Origin
        bool has[4] = { false, false, false, false };
        // <dark> 块：属于 xml 层，但只在 Theme::Dark() 为真时参与取值。
        TokenValue darkValue;
        bool hasDark = false;
    };

    struct TableCache {
        TokenTable table;
        uint32_t version = 0;
    };

    const TokenValue* Lookup(const std::string& name, Origin* origin) const;
    void Store(const std::string& name, const TokenValue& v, Origin o);
    void StoreDark(const std::string& name, const TokenValue& v);
    void WarnCodeShadowingXml(const std::string& name);
    void Rebuild() const;    // 重建扁平表（在版本变化后按需调用）
    const TokenTable& ResolvedTable() const;

    std::unordered_map<std::string, Slot> slots_;
    mutable std::shared_ptr<const TableCache> cache_;
    mutable uint32_t version_ = 1;
    bool dark_ = false;
    std::unordered_set<std::string> warned_;
    std::wstring xmlPath_;
    WarnFn warn_;

    friend class XmlParser;
    friend class StyleSnapshot;
};

// 把 "#RRGGBB" / "#AARRGGBB" / "0xAARRGGBB" / "r,g,b,a" 解析成颜色。
XGUI_API bool ParseColor(const char* s, Color* out);

} // namespace xgui
