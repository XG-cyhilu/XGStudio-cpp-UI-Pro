// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 基础几何与颜色。库内一律使用 DIP（设备无关像素），DPI 缩放由渲染器承担。

#pragma once

#include <windows.h>
#include <d2d1.h>

#include <algorithm>
#include <cstdint>

namespace xgui {

struct Point {
    float x = 0.f;
    float y = 0.f;
    Point() = default;
    Point(float px, float py) : x(px), y(py) {}
};

struct Size {
    float w = 0.f;
    float h = 0.f;
};

struct Insets {
    float l = 0.f, t = 0.f, r = 0.f, b = 0.f;
    Insets() = default;
    Insets(float all) : l(all), t(all), r(all), b(all) {}
    Insets(float left, float top, float right, float bottom)
        : l(left), t(top), r(right), b(bottom) {}
    float H() const { return l + r; }
    float V() const { return t + b; }
    bool Zero() const { return l == 0.f && t == 0.f && r == 0.f && b == 0.f; }
};

struct Rect {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;

    Rect() = default;
    Rect(float rx, float ry, float rw, float rh) : x(rx), y(ry), w(rw), h(rh) {}

    static Rect XYWH(float rx, float ry, float rw, float rh) { return Rect(rx, ry, rw, rh); }
    static Rect LTRB(float l, float t, float r, float b) { return Rect(l, t, r - l, b - t); }

    float L() const { return x; }
    float T() const { return y; }
    float R() const { return x + w; }
    float B() const { return y + h; }
    float CX() const { return x + w * 0.5f; }
    float CY() const { return y + h * 0.5f; }

    bool Empty() const { return w <= 0.f || h <= 0.f; }

    bool Contains(const Point& p) const {
        return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
    }

    bool Intersects(const Rect& o) const {
        return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h;
    }

    Rect Intersect(const Rect& o) const {
        float l = (std::max)(x, o.x);
        float t = (std::max)(y, o.y);
        float r = (std::min)(x + w, o.x + o.w);
        float b = (std::min)(y + h, o.y + o.h);
        if (r <= l || b <= t) return Rect();
        return Rect(l, t, r - l, b - t);
    }

    Rect Union(const Rect& o) const {
        if (Empty()) return o;
        if (o.Empty()) return *this;
        float l = (std::min)(x, o.x);
        float t = (std::min)(y, o.y);
        float r = (std::max)(x + w, o.x + o.w);
        float b = (std::max)(y + h, o.y + o.h);
        return Rect(l, t, r - l, b - t);
    }

    Rect Inflate(float d) const { return Rect(x - d, y - d, w + 2 * d, h + 2 * d); }
    Rect Inflate(const Insets& in) const {
        return Rect(x - in.l, y - in.t, w + in.H(), h + in.V());
    }
    Rect Deflate(const Insets& in) const {
        return Rect(x + in.l, y + in.t, w - in.H(), h - in.V());
    }

    Rect WithHeight(float nh) const { return Rect(x, y, w, nh); }
    Rect WithWidth(float nw) const { return Rect(x, y, nw, h); }

    D2D1_RECT_F D2D() const { return D2D1::RectF(x, y, x + w, y + h); }
};

struct Color {
    float r = 0.f, g = 0.f, b = 0.f, a = 1.f;

    Color() = default;
    Color(float cr, float cg, float cb, float ca = 1.f) : r(cr), g(cg), b(cb), a(ca) {}

    static Color Rgb(int cr, int cg, int cb, int ca = 255) {
        return Color(cr / 255.f, cg / 255.f, cb / 255.f, ca / 255.f);
    }

    // 0xAARRGGBB
    static Color Hex(uint32_t argb) {
        return Color(((argb >> 16) & 0xFF) / 255.f,
                     ((argb >> 8) & 0xFF) / 255.f,
                     (argb & 0xFF) / 255.f,
                     ((argb >> 24) & 0xFF) / 255.f);
    }

    static Color White(float ca = 1.f) { return Color(1.f, 1.f, 1.f, ca); }
    static Color Black(float ca = 1.f) { return Color(0.f, 0.f, 0.f, ca); }
    static Color Transparent() { return Color(0.f, 0.f, 0.f, 0.f); }

    Color WithAlpha(float ca) const { return Color(r, g, b, ca); }
    // 插值按 alpha 加权（等价于预乘后插值）。直接从"全透明"过渡到实色时，
    // 逐通道线性插值会经过 (0,0,0) 这个脏点——淡入的按钮会先黑一下。
    Color Mix(const Color& o, float t) const {
        const float outA = a + (o.a - a) * t;
        if (outA <= 0.0001f) return Color(0.f, 0.f, 0.f, 0.f);
        const float wa = a * (1.f - t) / outA;
        const float wb = o.a * t / outA;
        return Color(r * wa + o.r * wb, g * wa + o.g * wb, b * wa + o.b * wb, outA);
    }

    // 量化成 8bit 便于做笔刷缓存 key
    uint32_t Key() const {
        auto q = [](float v) { return (uint32_t)((std::max)(0.f, (std::min)(1.f, v)) * 255.f + 0.5f); };
        return (q(a) << 24) | (q(r) << 16) | (q(g) << 8) | q(b);
    }

    D2D1_COLOR_F D2D() const { return D2D1::ColorF(r, g, b, a); }
};

inline float Clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }

} // namespace xgui
