// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 配色小工具：给一个主色，派生整套副色，并可按 theme.xml / C++ 两种格式直接落盘。
//
//   XGUIAccent #0F6CBD
//   XGUIAccent #0F6CBD --dark
//   XGUIAccent #0F6CBD --xml  > accent.xml
//   XGUIAccent #0F6CBD --code

#include "xgui/Palette.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace xgui;

namespace {

std::string HexOf(const Color& c) {
    auto q = [](float v) { return (int)(Clampf(v, 0.f, 1.f) * 255.f + 0.5f); };
    int r = q(c.r), g = q(c.g), b = q(c.b), a = q(c.a);
    char buf[16];
    if (a == 255) sprintf_s(buf, "#%02X%02X%02X", r, g, b);
    else sprintf_s(buf, "#%02X%02X%02X%02X", a, r, g, b);
    return buf;
}

void Row(const char* name, const Color& c, const Color& surface, const char* note = "") {
    printf("  %-12s %-10s  L*%-5.1f  vs 底 %5.2f:1  %s\n", name, HexOf(c).c_str(),
           (double)(RelativeLuminance(c) * 100.f), (double)ContrastRatio(c, surface), note);
}

void PrintXml(const AccentPalette& p, bool dark) {
    printf("<!-- XGStudio accent palette (%s) -->\n", dark ? "dark" : "light");
    printf("<theme name=\"accent\">\n");
    auto emit = [](const char* name, const Color& c) {
        printf("  <token name=\"%s\" type=\"color\" value=\"%s\"/>\n", name, HexOf(c).c_str());
    };
    emit("accent.base", p.rest);
    emit("accent.hover", p.hover);
    emit("accent.pressed", p.pressed);
    emit("accent.selected", p.selected);
    emit("accent.subtle", p.subtle);
    emit("accent.border", p.border);
    emit("accent.disabled", p.disabled);
    emit("text.onAccent", p.onAccent);
    emit("focus.ring", p.focusRing);
    for (int i = 0; i < 8; ++i) {
        char name[32];
        sprintf_s(name, "accent.tint.%d", i + 1);
        emit(name, p.tints[i]);
    }
    for (int i = 0; i < 5; ++i) {
        char name[32];
        sprintf_s(name, "accent.shade.%d", i + 1);
        emit(name, p.shades[i]);
    }
    printf("</theme>\n");
}

void PrintCode(const AccentPalette& p) {
    printf("// 代码层优先级最高，压过 xml\n");
    printf("theme.SetColor(\"accent.base\", Color::Hex(%s), Origin::Code);\n", HexOf(p.rest).c_str());
    printf("theme.SetColor(\"accent.hover\", Color::Hex(%s), Origin::Code);\n", HexOf(p.hover).c_str());
    printf("theme.SetColor(\"accent.pressed\", Color::Hex(%s), Origin::Code);\n", HexOf(p.pressed).c_str());
    printf("theme.SetColor(\"accent.selected\", Color::Hex(%s), Origin::Code);\n", HexOf(p.selected).c_str());
    printf("theme.SetColor(\"accent.subtle\", Color::Hex(%s), Origin::Code);\n", HexOf(p.subtle).c_str());
    printf("theme.SetColor(\"accent.border\", Color::Hex(%s), Origin::Code);\n", HexOf(p.border).c_str());
    printf("theme.SetColor(\"accent.disabled\", Color::Hex(%s), Origin::Code);\n", HexOf(p.disabled).c_str());
    printf("theme.SetColor(\"text.onAccent\", Color::Hex(%s), Origin::Code);\n", HexOf(p.onAccent).c_str());
}

int Usage() {
    printf(
        "用法: XGUIAccent <#RRGGBB|r,g,b> [选项]\n"
        "  --dark            按深色主题派生\n"
        "  --surface <color> 指定底色（默认浅色 #F3F3F3 / 深色 #202020）\n"
        "  --xml             只输出 theme.xml 片段\n"
        "  --code            只输出 C++ 片段\n"
        "  -h, --help\n");
    return 1;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return Usage();

    Color accent;
    {
        char utf8[64] = {};
        WideCharToMultiByte(CP_UTF8, 0, argv[1], -1, utf8, sizeof(utf8), nullptr, nullptr);
        if (!ParseColor(utf8, &accent)) {
            printf("主色解析失败：%ls\n", argv[1]);
            return 1;
        }
    }

    bool dark = false, xmlOnly = false, codeOnly = false;
    Color surface = Color::Hex(0xFFF3F3F3);

    for (int i = 2; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a == L"--dark") dark = true;
        else if (a == L"--xml") xmlOnly = true;
        else if (a == L"--code") codeOnly = true;
        else if (a == L"--surface" && i + 1 < argc) {
            char utf8[64] = {};
            WideCharToMultiByte(CP_UTF8, 0, argv[++i], -1, utf8, sizeof(utf8), nullptr, nullptr);
            ParseColor(utf8, &surface);
        } else if (a == L"-h" || a == L"--help") return Usage();
    }
    if (dark && ContrastRatio(surface, Color::Hex(0xFF202020)) > 1.6f) surface = Color::Hex(0xFF202020);

    AccentPalette p = dark ? DeriveAccentDark(accent, surface)
                           : DeriveAccent(accent, surface);

    if (xmlOnly) { PrintXml(p, dark); return 0; }
    if (codeOnly) { PrintCode(p); return 0; }

    printf("主色 %s  →  底色 %s  (%s)\n\n", HexOf(p.rest).c_str(), HexOf(surface).c_str(),
           dark ? "dark" : "light");
    Row("rest", p.rest, surface);
    Row("hover", p.hover, surface);
    Row("pressed", p.pressed, surface);
    Row("selected", p.selected, surface);
    Row("subtle", p.subtle, surface);
    Row("border", p.border, surface, "描边/焦点描边");
    Row("disabled", p.disabled, surface);
    Row("focusRing", p.focusRing, surface, "焦点环");
    printf("  %-12s %-10s  %s 上对比 %5.2f:1  %s\n", "onAccent", HexOf(p.onAccent).c_str(),
           HexOf(p.rest).c_str(), (double)p.onAccentContrast,
           p.onAccentContrast >= 4.5f ? "AA" : (p.onAccentContrast >= 3.f ? "AA-large" : "低于 3:1"));

    printf("\n色阶 tint（深→浅）：");
    for (int i = 0; i < 8; ++i) printf(" %s", HexOf(p.tints[i]).c_str());
    printf("\n色阶 shade（浅→深）：");
    for (int i = 0; i < 5; ++i) printf(" %s", HexOf(p.shades[i]).c_str());
    printf("\n\n");

    printf("对比度检查（WCAG 2.1）：\n");
    printf("  正文压在 surface   %5.2f:1  %s\n", (double)p.restOnSurface,
           p.restOnSurface >= 4.5f ? "AA" : (p.restOnSurface >= 3.f ? "仅大字/图形" : "不足 3:1"));
    printf("  禁用压在 surface   %5.2f:1  %s\n", (double)p.disabledOnSurface,
           p.disabledOnSurface >= 3.f ? "可辨认" : "太淡，换 --dark 或加深主色");

    printf("\n复制到 theme.xml：XGUIAccent <色> %s\n", dark ? "--dark --xml" : "--xml");
    return 0;
}
