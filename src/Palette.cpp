// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Palette.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace xgui {

namespace {

struct Lab {
    float L, a, b;
};
struct Lch {
    float L, C, h;
};

float SrgbToLinear(float c) {
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

float LinearToSrgb(float c) {
    c = Clampf(c, 0.f, 1.f);
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.f / 2.4f) - 0.055f;
}

Lab ToLab(const Color& c) {
    float r = SrgbToLinear(c.r), g = SrgbToLinear(c.g), b = SrgbToLinear(c.b);

    float l = 0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b;
    float m = 0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b;
    float s = 0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b;

    l = std::cbrt(l);
    m = std::cbrt(m);
    s = std::cbrt(s);

    return Lab{
        0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
        1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
        0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s,
    };
}

Color FromLab(const Lab& lab, float alpha = 1.f) {
    float l = lab.L + 0.3963377774f * lab.a + 0.2158037573f * lab.b;
    float m = lab.L - 0.1055613458f * lab.a - 0.0638541728f * lab.b;
    float s = lab.L - 0.0894841775f * lab.a - 1.2914855480f * lab.b;

    l = l * l * l;
    m = m * m * m;
    s = s * s * s;

    float r = +4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s;
    float g = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s;
    float b = -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s;

    return Color(LinearToSrgb(r), LinearToSrgb(g), LinearToSrgb(b), alpha);
}

Lch ToLch(const Color& c) {
    Lab lab = ToLab(c);
    float C = std::sqrt(lab.a * lab.a + lab.b * lab.b);
    float h = std::atan2(lab.b, lab.a);           // 弧度
    return Lch{ lab.L, C, h };
}

Color FromLch(const Lch& lch, float alpha = 1.f) {
    // 超出色域时按彩度回退，避免撞出负值
    float C = lch.C;
    for (int i = 0; i < 8 && C > 0.f; ++i) {
        Color c = FromLab(Lab{ lch.L, C * std::cos(lch.h), C * std::sin(lch.h) }, alpha);
        if (c.r >= 0.f && c.r <= 1.f && c.g >= 0.f && c.g <= 1.f && c.b >= 0.f && c.b <= 1.f)
            return c;
        C *= 0.88f;
    }
    return FromLab(Lab{ lch.L, 0.f, 0.f }, alpha);
}

Color Move(Color c, float dL, float cMul) {
    Lch lch = ToLch(c);
    lch.L = Clampf(lch.L + dL, 0.f, 1.f);
    lch.C = (std::max)(0.f, lch.C * cMul);
    return FromLch(lch);
}

} // namespace

float RelativeLuminance(const Color& c) {
    float r = SrgbToLinear(Clampf(c.r, 0.f, 1.f));
    float g = SrgbToLinear(Clampf(c.g, 0.f, 1.f));
    float b = SrgbToLinear(Clampf(c.b, 0.f, 1.f));
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

float ContrastRatio(const Color& a, const Color& b) {
    float la = RelativeLuminance(a) + 0.05f;
    float lb = RelativeLuminance(b) + 0.05f;
    return la > lb ? la / lb : lb / la;
}

bool ParseColor(const char* text, Color* out) {
    if (!text || !out) return false;
    while (*text == ' ' || *text == '#') ++text;

    if (std::strchr(text, ',')) {
        int r = 0, g = 0, b = 0, a = 255;
        int n = sscanf_s(text, "%d,%d,%d,%d", &r, &g, &b, &a);
        if (n < 3) return false;
        *out = Color::Rgb(r, g, b, n >= 4 ? a : 255);
        return true;
    }

    unsigned long v = std::strtoul(text, nullptr, 16);
    size_t len = 0;
    for (const char* p = text; isxdigit((unsigned char)*p); ++p) ++len;
    if (len == 6) v |= 0xFF000000ul;
    if (len != 6 && len != 8) return false;
    *out = Color::Hex((uint32_t)v);
    return true;
}

AccentPalette DeriveAccent(const Color& accent, const Color& surface) {
    AccentPalette p;
    p.rest = accent;
    p.hover = Move(accent, +0.045f, 1.02f);
    p.pressed = Move(accent, -0.05f, 1.0f);

    Lch base = ToLch(accent);
    // 浅底：亮度拉到接近 surface，彩度压到 1/4 左右
    p.selected = FromLch(Lch{ 0.88f, base.C * 0.42f, base.h });
    p.subtle = FromLch(Lch{ 0.955f, base.C * 0.28f, base.h });
    p.border = FromLch(Lch{ 0.72f, base.C * 0.55f, base.h });

    // 禁用：去彩度 + 提亮，但仍要能看见
    p.disabled = FromLch(Lch{ 0.80f, base.C * 0.16f, base.h });

    p.focusRing = Move(accent, +0.03f, 1.0f);

    Color white = Color::White();
    Color dark = Color::Hex(0xFF101010);
    p.onAccent = ContrastRatio(white, accent) >= ContrastRatio(dark, accent) ? white : dark;

    for (int i = 0; i < 8; ++i) {                        // 深 → 浅
        float L = 0.42f + (0.98f - 0.42f) * ((float)i / 7.f);
        p.tints[i] = FromLch(Lch{ L, base.C * (0.20f + 0.55f * (1.f - (float)i / 7.f)), base.h });
    }
    for (int i = 0; i < 5; ++i) {                        // 浅 → 深
        float L = 0.86f - 0.11f * (float)i;
        p.shades[i] = FromLch(Lch{ L, base.C * 0.7f, base.h });
    }

    p.restOnSurface = ContrastRatio(accent, surface);
    p.onAccentContrast = ContrastRatio(p.onAccent, accent);
    p.disabledOnSurface = ContrastRatio(p.disabled, surface);
    return p;
}

AccentPalette DeriveAccentDark(const Color& accent, const Color& surface) {
    AccentPalette p = DeriveAccent(accent, surface);
    // 深色主题里"浅底"要往暗走，选中/淡底反过来
    Lch base = ToLch(accent);
    p.hover = Move(accent, +0.06f, 1.f);
    p.pressed = Move(accent, -0.03f, 1.f);
    p.selected = FromLch(Lch{ 0.26f, base.C * 0.45f, base.h });
    p.subtle = FromLch(Lch{ 0.19f, base.C * 0.3f, base.h });
    p.border = FromLch(Lch{ 0.55f, base.C * 0.6f, base.h });
    p.disabled = FromLch(Lch{ 0.42f, base.C * 0.14f, base.h });

    Color white = Color::White();
    p.onAccent = ContrastRatio(white, accent) >= ContrastRatio(Color::Hex(0xFF101010), accent)
                     ? white
                     : Color::Hex(0xFF101010);

    p.restOnSurface = ContrastRatio(accent, surface);
    p.onAccentContrast = ContrastRatio(p.onAccent, accent);
    p.disabledOnSurface = ContrastRatio(p.disabled, surface);
    return p;
}

} // namespace xgui
