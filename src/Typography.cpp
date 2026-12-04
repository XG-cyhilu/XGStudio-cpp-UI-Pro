// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Typography.h"

#include <cwchar>

namespace xgui {

namespace {

struct Row {
    TypeRole role;
    const char* key;
    const char* name;
    TypeStyle style;
};

const Row kRows[] = {
    { TypeRole::Caption2,         "caption2",          "Caption 2",          { 10.f, 14.f, 400 } },
    { TypeRole::Caption2Strong,   "caption2.strong",   "Caption 2 Strong",   { 10.f, 14.f, 600 } },
    { TypeRole::Caption1,         "caption1",          "Caption 1",          { 12.f, 16.f, 400 } },
    { TypeRole::Caption1Strong,   "caption1.strong",   "Caption 1 Strong",   { 12.f, 16.f, 600 } },
    { TypeRole::Caption1Stronger, "caption1.stronger", "Caption 1 Stronger", { 12.f, 16.f, 700 } },
    { TypeRole::Body1,            "body1",             "Body 1",             { 14.f, 20.f, 400 } },
    { TypeRole::Body1Strong,      "body1.strong",      "Body 1 Strong",      { 14.f, 20.f, 600 } },
    { TypeRole::Body1Stronger,    "body1.stronger",    "Body 1 Stronger",    { 14.f, 20.f, 700 } },
    { TypeRole::Subtitle2,        "subtitle2",         "Subtitle 2",         { 16.f, 22.f, 600 } },
    { TypeRole::Subtitle2Stronger,"subtitle2.stronger","Subtitle 2 Stronger", { 16.f, 22.f, 700 } },
    { TypeRole::Subtitle1,        "subtitle1",         "Subtitle 1",         { 20.f, 26.f, 600 } },
    { TypeRole::Title3,           "title3",            "Title 3",            { 24.f, 32.f, 600 } },
    { TypeRole::Title2,           "title2",            "Title 2",            { 28.f, 36.f, 600 } },
    { TypeRole::Title1,           "title1",            "Title 1",            { 32.f, 40.f, 600 } },
    { TypeRole::LargeTitle,       "largeTitle",        "Large Title",        { 40.f, 52.f, 600 } },
    { TypeRole::Display,          "display",           "Display",            { 68.f, 92.f, 600 } },
};

} // namespace

TypeStyle TypeStyleFor(TypeRole role) {
    for (const Row& r : kRows) {
        if (r.role == role) return r.style;
    }
    return TypeStyle{};
}

const char* TypeRoleKey(TypeRole role) {
    for (const Row& r : kRows) {
        if (r.role == role) return r.key;
    }
    return "body1";
}

const char* TypeRoleName(TypeRole role) {
    for (const Row& r : kRows) {
        if (r.role == role) return r.name;
    }
    return "Body 1";
}

TypeRole TypeRoleFromName(const std::wstring& name) {
    for (const Row& r : kRows) {
        // 只用来从日志/配置里回读，逐字节比较即可
        const char* n = r.name;
        size_t i = 0;
        for (; i < name.size() && n[i] && (char)name[i] == n[i]; ++i) {}
        if (i == name.size() && n[i] == '\0') return r.role;
    }
    return TypeRole::Body1;
}

} // namespace xgui
