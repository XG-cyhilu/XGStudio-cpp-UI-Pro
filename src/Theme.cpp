// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Theme.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace xgui {

namespace {

// xml 里的文字值按 UTF-8 进，内部统一宽字符。
std::wstring ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int len = ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)len, L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], len);
    return w;
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

bool ParseDouble(const std::string& s, double* out) {
    if (s.empty()) return false;
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    if (end != s.c_str() + s.size()) return false;
    if (!std::isfinite(v)) return false;
    *out = v;
    return true;
}

// 只处理最常见的五个实体，主题文件里够用。
std::string Unescape(std::string s) {
    struct Pair { const char* from; const char* to; };
    static const Pair kPairs[] = {
        { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&apos;", "'" },
    };
    for (const Pair& p : kPairs) {
        size_t pos = 0;
        while ((pos = s.find(p.from, pos)) != std::string::npos) {
            s.replace(pos, std::strlen(p.from), p.to);
            pos += std::strlen(p.to);
        }
    }
    return s;
}

std::string StripComments(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    size_t i = 0;
    while (i < src.size()) {
        if (src.compare(i, 4, "<!--") == 0) {
            size_t end = src.find("-->", i + 4);
            if (end == std::string::npos) break;   // 未闭合，后面全丢弃
            i = end + 3;
            continue;
        }
        out.push_back(src[i++]);
    }
    return out;
}

bool ParseAttrs(const std::string& rest,
                std::vector<std::pair<std::string, std::string>>* out,
                std::string* err) {
    size_t i = 0;
    while (i < rest.size()) {
        while (i < rest.size() && std::isspace((unsigned char)rest[i])) ++i;
        if (i >= rest.size()) break;

        size_t ks = i;
        while (i < rest.size() && rest[i] != '=' && !std::isspace((unsigned char)rest[i])) ++i;
        if (i == ks) {
            *err = "属性名为空";
            return false;
        }
        std::string key = rest.substr(ks, i - ks);

        while (i < rest.size() && std::isspace((unsigned char)rest[i])) ++i;
        if (i >= rest.size() || rest[i] != '=') {
            *err = "属性缺少 '='：" + key;
            return false;
        }
        ++i;
        while (i < rest.size() && std::isspace((unsigned char)rest[i])) ++i;
        if (i >= rest.size()) {
            *err = "属性缺少值：" + key;
            return false;
        }

        std::string val;
        if (rest[i] == '"' || rest[i] == '\'') {
            char quote = rest[i++];
            size_t vs = i;
            while (i < rest.size() && rest[i] != quote) ++i;
            if (i >= rest.size()) {
                *err = "属性未闭合：" + key;
                return false;
            }
            val = rest.substr(vs, i - vs);
            ++i;
        } else {
            size_t vs = i;
            while (i < rest.size() && !std::isspace((unsigned char)rest[i])) ++i;
            val = rest.substr(vs, i - vs);
        }
        out->emplace_back(key, Unescape(val));
    }
    return true;
}

const std::string* FindAttr(const std::vector<std::pair<std::string, std::string>>& attrs,
                            const char* key) {
    for (const auto& a : attrs) {
        if (a.first == key) return &a.second;
    }
    return nullptr;
}

Origin HighestOrigin(const bool* has) {
    for (int i = 3; i >= 1; --i) {
        if (has[i]) return (Origin)i;
    }
    return Origin::None;
}

} // namespace

bool ParseColor(const char* s, Color* out) {
    if (!s || !out) return false;
    std::string str = Trim(std::string(s));
    if (str.empty()) return false;

    // "r,g,b" / "r,g,b,a"
    if (str.find(',') != std::string::npos) {
        std::vector<double> parts;
        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ',')) {
            double v = 0.0;
            if (!ParseDouble(Trim(item), &v)) return false;
            parts.push_back(v);
        }
        if (parts.size() != 3 && parts.size() != 4) return false;
        float a = parts.size() == 4 ? (float)(parts[3] / 255.0) : 1.f;
        *out = Color::Rgb((int)parts[0], (int)parts[1], (int)parts[2], (int)(a * 255.f + 0.5f));
        return true;
    }

    std::string hex = str;
    if (hex.compare(0, 2, "0x") == 0 || hex.compare(0, 2, "0X") == 0) hex = hex.substr(2);
    else if (hex[0] == '#') hex = hex.substr(1);

    if (hex.size() != 6 && hex.size() != 8) return false;
    for (char c : hex) {
        if (!std::isxdigit((unsigned char)c)) return false;
    }
    uint32_t v = (uint32_t)std::strtoul(hex.c_str(), nullptr, 16);
    if (hex.size() == 6) v |= 0xFF000000u;   // 无 alpha 视为不透明
    *out = Color::Hex(v);
    return true;
}

// ---------------------------------------------------------------------------
// Theme
// ---------------------------------------------------------------------------

Theme::Theme() = default;
Theme::~Theme() = default;

void Theme::Store(const std::string& name, const TokenValue& v, Origin o) {
    const int idx = (int)o;
    Slot& slot = slots_[name];
    slot.value[idx] = v;
    slot.has[idx] = true;
    if (o == Origin::Xml && slot.has[(int)Origin::Code]) WarnCodeShadowingXml(name);
    ++version_;
    cache_.reset();
}

void Theme::WarnCodeShadowingXml(const std::string& name) {
    if (!warned_.insert(name).second) return;   // 一个 token 只提醒一次
    if (warn_) warn_("token \"" + name + "\" 已由代码声明，xml 中的值被忽略");
}

void Theme::SetDark(bool dark) {
    if (dark_ == dark) return;
    dark_ = dark;
    ++version_;
    cache_.reset();
}

void Theme::StoreDark(const std::string& name, const TokenValue& v) {
    Slot& slot = slots_[name];
    slot.darkValue = v;
    slot.hasDark = true;
    ++version_;
    cache_.reset();
}

void Theme::SetNumber(const char* name, double v, Origin o) {
    if (!name) return;
    TokenValue tv;
    tv.type = TokenType::Number;
    tv.number = v;
    Store(name, tv, o);
}

void Theme::SetColor(const char* name, const Color& c, Origin o) {
    if (!name) return;
    TokenValue tv;
    tv.type = TokenType::Color;
    tv.color = c;
    Store(name, tv, o);
}

void Theme::SetText(const char* name, const wchar_t* v, Origin o) {
    if (!name) return;
    TokenValue tv;
    tv.type = TokenType::Text;
    tv.text = v ? v : L"";
    Store(name, tv, o);
}

void Theme::SetBool(const char* name, bool v, Origin o) {
    if (!name) return;
    TokenValue tv;
    tv.type = TokenType::Bool;
    tv.boolean = v;
    Store(name, tv, o);
}

void Theme::MergeFrom(const Theme& other, Origin from, Origin to) {
    const int idx = (int)from;
    for (const auto& kv : other.slots_) {
        if (kv.second.has[idx]) Store(kv.first, kv.second.value[idx], to);
    }
}

void Theme::Rebuild() const {
    std::shared_ptr<TableCache> cache = std::make_shared<TableCache>();
    cache->version = version_;
    cache->table.reserve(slots_.size());
    for (const auto& kv : slots_) {
        // 深色优先：<dark> 块 > 代码 > 浅色 xml > 预设
        if (dark_ && kv.second.hasDark) {
            cache->table.emplace(kv.first, kv.second.darkValue);
            continue;
        }
        Origin o = HighestOrigin(kv.second.has);
        if (o == Origin::None) continue;
        cache->table.emplace(kv.first, kv.second.value[(int)o]);
    }
    cache_ = std::move(cache);
}

const TokenTable& Theme::ResolvedTable() const {
    if (!cache_ || cache_->version != version_) Rebuild();
    return cache_->table;
}

const TokenTable& Theme::Table() const { return ResolvedTable(); }

bool Theme::Has(const std::string& name) const {
    auto it = slots_.find(name);
    if (it == slots_.end()) return false;
    return HighestOrigin(it->second.has) != Origin::None;
}

Origin Theme::OriginOf(const std::string& name) const {
    auto it = slots_.find(name);
    if (it == slots_.end()) return Origin::None;
    return HighestOrigin(it->second.has);
}

// 取值统一走 slot，避免再维护一张临时表。
const TokenValue* Theme::Lookup(const std::string& name, Origin* origin) const {
    auto it = slots_.find(name);
    if (it == slots_.end()) return nullptr;
    if (dark_ && it->second.hasDark) {
        if (origin) *origin = Origin::Xml;
        return &it->second.darkValue;
    }
    Origin o = Origin::None;
    for (int i = 3; i >= 1; --i) {
        if (it->second.has[i]) { o = (Origin)i; break; }
    }
    if (o == Origin::None) return nullptr;
    if (origin) *origin = o;
    return &it->second.value[(int)o];
}

bool Theme::GetNumber(const std::string& name, float* out) const {
    const TokenValue* v = Lookup(name, nullptr);
    if (!v) return false;
    if (v->type == TokenType::Number) { *out = (float)v->number; return true; }
    if (v->type == TokenType::Bool) { *out = v->boolean ? 1.f : 0.f; return true; }
    return false;
}

bool Theme::GetColor(const std::string& name, Color* out) const {
    const TokenValue* v = Lookup(name, nullptr);
    if (!v || v->type != TokenType::Color) return false;
    *out = v->color;
    return true;
}

bool Theme::GetText(const std::string& name, std::wstring* out) const {
    const TokenValue* v = Lookup(name, nullptr);
    if (!v || v->type != TokenType::Text) return false;
    *out = v->text;
    return true;
}

bool Theme::GetBool(const std::string& name, bool* out) const {
    const TokenValue* v = Lookup(name, nullptr);
    if (!v || v->type != TokenType::Bool) return false;
    *out = v->boolean;
    return true;
}

float Theme::Number(const std::string& name, float fallback) const {
    float v = fallback;
    return GetNumber(name, &v) ? v : fallback;
}

Color Theme::ColorOf(const std::string& name, const Color& fallback) const {
    Color c = fallback;
    return GetColor(name, &c) ? c : fallback;
}

std::wstring Theme::TextOf(const std::string& name, const wchar_t* fallback) const {
    std::wstring s;
    if (GetText(name, &s)) return s;
    return fallback ? fallback : L"";
}

bool Theme::BoolOf(const std::string& name, bool fallback) const {
    bool b = fallback;
    return GetBool(name, &b) ? b : fallback;
}

void Theme::ForEach(
    const std::function<void(const std::string&, Origin, const TokenValue&)>& fn) const {
    std::vector<std::string> names;
    names.reserve(slots_.size());
    for (const auto& kv : slots_) {
        if (HighestOrigin(kv.second.has) != Origin::None) names.push_back(kv.first);
    }
    std::sort(names.begin(), names.end());
    for (const std::string& n : names) {
        const Slot& slot = slots_.at(n);
        if (dark_ && slot.hasDark) {
            fn(n, Origin::Xml, slot.darkValue);
            continue;
        }
        Origin o = HighestOrigin(slot.has);
        fn(n, o, slot.value[(int)o]);
    }
}
void Theme::ClearXml() {
    for (auto& kv : slots_) {
        kv.second.has[(int)Origin::Xml] = false;
        kv.second.value[(int)Origin::Xml] = TokenValue();
        kv.second.hasDark = false;
        kv.second.darkValue = TokenValue();
    }
    ++version_;
    cache_.reset();
}


// ---------------------------------------------------------------------------
// xml
// ---------------------------------------------------------------------------

class XmlParser {
public:
    static bool Run(const std::string& src, Theme& theme, std::vector<std::string>* errs) {
        bool ok = true;
        std::string s = StripComments(src);
        // 去 BOM
        if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB &&
            (unsigned char)s[2] == 0xBF) {
            s.erase(0, 3);
        }

        std::vector<std::string> groups;
        bool inDark = false;   // <dark> 块：深色专用值
        size_t i = 0;
        while (true) {
            size_t lt = s.find('<', i);
            if (lt == std::string::npos) break;

            if (lt + 1 >= s.size()) {
                errs->push_back("文件末尾有多余的 '<'");
                return false;
            }

            char c = s[lt + 1];
            if (c == '?' || c == '!') {
                size_t end = s.find('>', lt);
                if (end == std::string::npos) {
                    errs->push_back("声明未闭合");
                    return false;
                }
                i = end + 1;
                continue;
            }

            bool closing = (c == '/');
            size_t gt = s.find('>', lt);
            if (gt == std::string::npos) {
                errs->push_back("标签未闭合（偏移 " + std::to_string(lt) + "）");
                return false;
            }

            size_t bodyStart = lt + (closing ? 2 : 1);
            std::string body = s.substr(bodyStart, gt - bodyStart);
            bool selfClose = false;
            if (!closing && !body.empty() && body.back() == '/') {
                selfClose = true;
                body.pop_back();
            }

            size_t k = 0;
            while (k < body.size() && !std::isspace((unsigned char)body[k])) ++k;
            std::string tag = body.substr(0, k);
            std::string rest = body.substr(k);

            i = gt + 1;

            if (closing) {
                if (tag == "group") {
                    if (groups.empty()) {
                        errs->push_back("多余的 </group>");
                        ok = false;
                    } else {
                        groups.pop_back();
                    }
                } else if (tag == "dark") {
                    inDark = false;
                }
                continue;
            }

            std::vector<std::pair<std::string, std::string>> attrs;
            std::string aerr;
            if (!ParseAttrs(rest, &attrs, &aerr)) {
                errs->push_back("标签 <" + tag + ">：" + aerr);
                ok = false;
                continue;
            }

            if (tag == "group") {
                const std::string* name = FindAttr(attrs, "name");
                if (!selfClose) groups.push_back(name ? *name : std::string());
                continue;
            }

            if (tag == "dark") {
                if (!selfClose) inDark = true;
                continue;
            }

            if (tag != "token") continue;   // 未知标签忽略，但子节点照常解析

            const std::string* name = FindAttr(attrs, "name");
            const std::string* value = FindAttr(attrs, "value");
            if (!name || name->empty() || !value) {
                errs->push_back("token 缺少 name 或 value");
                ok = false;
                continue;
            }

            std::string full;
            for (const std::string& g : groups) {
                if (g.empty()) continue;
                if (!full.empty()) full.push_back('.');
                full += g;
            }
            if (!full.empty()) full.push_back('.');
            full += *name;

            const std::string* typeAttr = FindAttr(attrs, "type");
            std::string type = typeAttr ? *typeAttr : std::string();
            std::for_each(type.begin(), type.end(), [](char& ch) { ch = (char)std::tolower((unsigned char)ch); });
            if (type.empty()) type = InferType(*value);

            auto put = [&](const TokenValue& tv) {
                if (inDark) theme.StoreDark(full, tv);
                else theme.Store(full, tv, Origin::Xml);
            };

            TokenValue tv;
            if (type == "number" || type == "float" || type == "numeric") {
                double d = 0.0;
                if (!ParseDouble(*value, &d)) {
                    errs->push_back("token \"" + full + "\" 不是合法数字：" + *value);
                    ok = false;
                    continue;
                }
                tv.type = TokenType::Number;
                tv.number = d;
                put(tv);
            } else if (type == "color" || type == "colour") {
                Color col;
                if (!ParseColor(value->c_str(), &col)) {
                    errs->push_back("token \"" + full + "\" 不是合法颜色：" + *value);
                    ok = false;
                    continue;
                }
                tv.type = TokenType::Color;
                tv.color = col;
                put(tv);
            } else if (type == "bool" || type == "boolean") {
                std::string v = *value;
                std::for_each(v.begin(), v.end(), [](char& ch) { ch = (char)std::tolower((unsigned char)ch); });
                if (v != "true" && v != "false") {
                    errs->push_back("token \"" + full + "\" 不是合法布尔值：" + *value);
                    ok = false;
                    continue;
                }
                tv.type = TokenType::Bool;
                tv.boolean = (v == "true");
                put(tv);
            } else if (type == "string" || type == "text") {
                tv.type = TokenType::Text;
                tv.text = ToWide(*value);
                put(tv);
            } else {
                errs->push_back("token \"" + full + "\" 无法识别类型：" + type);
                ok = false;
            }
        }

        if (!groups.empty()) {
            errs->push_back("存在未闭合的 <group>");
            ok = false;
        }
        return ok;
    }

private:
    static std::string InferType(const std::string& v) {
        if (!v.empty() && (v[0] == '#' || v.compare(0, 2, "0x") == 0 || v.compare(0, 2, "0X") == 0))
            return "color";
        if (v.find(',') != std::string::npos) return "color";
        if (v == "true" || v == "false") return "bool";
        double d = 0.0;
        if (ParseDouble(v, &d)) return "number";
        return "string";
    }
};

bool Theme::LoadXml(const std::string& utf8, std::string* err, bool replace) {
    if (replace) ClearXml();

    std::vector<std::string> errs;
    bool ok = XmlParser::Run(utf8, *this, &errs);

    if (!errs.empty() && err) {
        std::string msg;
        for (size_t i = 0; i < errs.size(); ++i) {
            if (i) msg += "\n";
            msg += errs[i];
        }
        *err = msg;
    }
    if (!errs.empty() && warn_) {
        for (const std::string& e : errs) warn_("xml: " + e);
    }
    return ok;
}

bool Theme::LoadXmlFile(const wchar_t* path, std::string* err) {
    if (!path) return false;
    std::ifstream file(std::filesystem::path(path), std::ios::binary);
    if (!file) {
        if (err) *err = "无法打开 xml 文件";
        return false;
    }
    std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (!LoadXml(data, err, true)) return false;
    xmlPath_ = path;
    return true;
}

bool Theme::ReloadXml(std::string* err) {
    if (xmlPath_.empty()) {
        if (err) *err = "还没有通过 LoadXmlFile 加载过 xml";
        return false;
    }
    return LoadXmlFile(xmlPath_.c_str(), err);
}

} // namespace xgui
