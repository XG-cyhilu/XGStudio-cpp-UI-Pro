// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 地基组件共用的量字/居中细节。只在实现层使用，不进公开头。

#pragma once

#include "xgui/Renderer.h"
#include "xgui/Style.h"
#include "xgui/Types.h"

#include <string>

namespace xgui {
namespace detail {

// 禁用态的前景：浅色下是 26% 黑，深色下不能用同一个灰——
// #BDBDBD 在 #202020 上亮得像正常文字，"禁用"读不出来。
inline Color DisabledForeground(bool dark) {
    return Color::Hex(dark ? 0xFF6E6E6E : 0xFFBDBDBD);
}

inline Rect CenterIn(const Rect& box, const Size& s) {
    return Rect(box.x + (box.w - s.w) * 0.5f, box.y + (box.h - s.h) * 0.5f, s.w, s.h);
}

// 文本在盒子里垂直居中：横向由 spec.align 负责，纵向这里补
inline float CenterY(const Rect& box, float textH) {
    return box.y + (box.h - textH) * 0.5f;
}

// 图标字体按平台回落：Win11 有 Segoe Fluent Icons，Win10 只有 Segoe MDL2 Assets。
// 缺字体时 DWrite 会画出豆腐块，宽度不为 0，所以必须问系统有没有这一族。
inline std::wstring PickIconFont(Renderer& r, const std::wstring& preferred) {
    if (!preferred.empty() && r.HasFontFamily(preferred.c_str())) return preferred;
    if (r.HasFontFamily(L"Segoe Fluent Icons")) return L"Segoe Fluent Icons";
    if (r.HasFontFamily(L"Segoe MDL2 Assets")) return L"Segoe MDL2 Assets";
    if (r.HasFontFamily(L"Segoe UI Symbol")) return L"Segoe UI Symbol";
    return L"Segoe UI";
}

} // namespace detail
} // namespace xgui
