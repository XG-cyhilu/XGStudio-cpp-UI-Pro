// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Fluent 2 字体 ramp。数值取自设计规范：
// Caption2 10/14、Caption1 12/16、Body1 14/20、Subtitle2 16/22、
// Subtitle1 20/26、Title3 24/32、Title2 28/36、Title1 32/40、
// LargeTitle 40/52、Display 68/92。Strong 变体只改字重。

#pragma once

#include <string>

namespace xgui {

enum class TypeRole {
    Caption2 = 0,
    Caption2Strong,
    Caption1,
    Caption1Strong,
    Caption1Stronger,
    Body1,
    Body1Strong,
    Body1Stronger,
    Subtitle2,
    Subtitle2Stronger,
    Subtitle1,
    Title3,
    Title2,
    Title1,
    LargeTitle,
    Display,
    Count
};

struct TypeStyle {
    float size = 14.f;     // 字号，DIP
    float line = 20.f;     // 行高，DIP
    int weight = 400;      // 400 / 600 / 700
};

// 内建 ramp（就算主题没写这些 token 也有正确值）
TypeStyle TypeStyleFor(TypeRole role);

// 该角色在主题里的 key，例如 "body1"、"body1.strong"
const char* TypeRoleKey(TypeRole role);
const char* TypeRoleName(TypeRole role);   // 用于日志

TypeRole TypeRoleFromName(const std::wstring& name);   // 不认识返回 Body1

} // namespace xgui
