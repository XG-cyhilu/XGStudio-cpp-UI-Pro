// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 命令执行：把 DrawList 翻译成实例。每个命令一个（文字是每个字形一个），
// 变换和裁剪都进实例字段，不再有逐命令的状态切换。
//
// 脏区不在这里剔除——直接把 DIP 脏区交给 D3D 的 scissor，
// 一个实例 160 字节，全量提交比逐条算包围盒便宜得多，也不会像原来那样
// 因为"变换后的坐标"算错而漏画。

#include "xgui/Renderer.h"

#include "d3d/RenderCore.h"

#include <d2d1_1helper.h>
#include <dwrite_3.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace xgui {

namespace {

// 位图图集边长，uv 归一化用（与 RenderCore::kImageSide 一致）
constexpr float kImageSideNorm = 2048.f;

// 2×3 仿射：x' = a*x + c*y + e, y' = b*x + d*y + f
struct XF {
    float a = 1.f, b = 0.f, c = 0.f, d = 1.f, e = 0.f, f = 0.f;

    Point Apply(float x, float y) const { return Point(a * x + c * y + e, b * x + d * y + f); }

    bool Invert(XF* out) const {
        const float det = a * d - b * c;
        if (std::fabs(det) < 1e-9f) return false;
        const float id = 1.f / det;
        out->a = d * id;
        out->b = -b * id;
        out->c = -c * id;
        out->d = a * id;
        out->e = -(out->a * e + out->c * f);
        out->f = -(out->b * e + out->d * f);
        return true;
    }

    // 内容尺寸 → 屏幕尺寸的平均缩放（只用来算抗锯齿与字号，不做精确映射）
    float UniformScale() const {
        const float sx = std::sqrt(a * a + b * b);
        const float sy = std::sqrt(c * c + d * d);
        return (sx + sy) * 0.5f;
    }
};

Rect TransformRect(const Rect& r, const XF& m) {
    const Point p0 = m.Apply(r.L(), r.T());
    const Point p1 = m.Apply(r.R(), r.B());
    return Rect::LTRB((std::min)(p0.x, p1.x), (std::min)(p0.y, p1.y),
                      (std::max)(p0.x, p1.x), (std::max)(p0.y, p1.y));
}

// 描边吸到设备像素中心：奇数宽（1px）的边界落在 X.5，偶数宽落在 X.0。
inline float SnapEdge(float v, float sc, bool oddPx) {
    float d = v * sc;
    return (oddPx ? (std::floor(d) + 0.5f) : std::round(d)) / sc;
}

void Premultiply(const Color& c, float* out) {
    out[0] = c.r * c.a;
    out[1] = c.g * c.a;
    out[2] = c.b * c.a;
    out[3] = c.a;
}

struct ClipState {
    Rect rect;          // 屏幕 DIP；空表示不裁
    float radius = 0.f;
};

// 文字：把布局里的字形逐个变成实例
struct GlyphSink : IDWriteTextRenderer {
    RenderCore* core = nullptr;
    std::vector<Inst>* out = nullptr;
    const XF* xf = nullptr;
    float dpiScale = 1.f;
    float pixelScale = 1.f;
    float opacity = 1.f;
    Color color;
    float originX = 0.f, originY = 0.f;
    const ClipState* clip = nullptr;
    uint32_t baked = 0, failed = 0;

    IFACEMETHOD(QueryInterface)(REFIID, void** obj) override {
        if (obj) *obj = nullptr;
        return E_NOINTERFACE;
    }
    IFACEMETHOD_(ULONG, AddRef)() override { return 1; }
    IFACEMETHOD_(ULONG, Release)() override { return 1; }
    IFACEMETHOD(IsPixelSnappingDisabled)(void*, BOOL* disabled) override {
        *disabled = TRUE;
        return S_OK;
    }
    IFACEMETHOD(GetCurrentTransform)(void*, DWRITE_MATRIX* m) override {
        *m = DWRITE_MATRIX{ 1, 0, 0, 1, 0, 0 };
        return S_OK;
    }
    IFACEMETHOD(GetPixelsPerDip)(void*, FLOAT* ppd) override {
        *ppd = 1.f;
        return S_OK;
    }
    IFACEMETHOD(DrawGlyphRun)(void*, FLOAT baselineX, FLOAT baselineY, DWRITE_MEASURING_MODE,
                              const DWRITE_GLYPH_RUN* run, const DWRITE_GLYPH_RUN_DESCRIPTION*,
                              IUnknown*) override {
        const float em = run->fontEmSize;
        const float emPx = em * dpiScale;
        float penX = baselineX;

        for (UINT32 i = 0; i < run->glyphCount; ++i) {
            const UINT16 gi = run->glyphIndices[i];
            const float adv = run->glyphAdvances ? run->glyphAdvances[i] : em * 0.5f;
            const DWRITE_GLYPH_OFFSET go =
                run->glyphOffsets ? run->glyphOffsets[i] : DWRITE_GLYPH_OFFSET{ 0.f, 0.f };

            uint64_t key = ((uint64_t)(uintptr_t)run->fontFace >> 4) * 0x9E3779B1ull;
            key ^= ((uint64_t)(uint32_t)(emPx * 8.f + 0.5f) << 40);
            key ^= (uint64_t)gi * 0x85EBCA6Bull;

            GlyphSprite s;
            if (!core->BakedGlyph(key, run->fontFace, gi, emPx, &s)) {
                ++failed;
                penX += adv;
                continue;
            }
            ++baked;
            if (s.w > 0.f) {
                // 字形落位必须吸整像素：quad 边界落在半像素上，point 采样会把同一行
                // texel 采两次、跳过另一行，观感就是笔画"重影"、竖向发毛。
                const float px = 1.f / dpiScale;
                float gx = originX + penX + go.advanceOffset + s.bearingX / dpiScale;
                float gy = originY + baselineY - go.ascenderOffset + s.bearingY / dpiScale;
                gx = std::round(gx / px) * px;
                gy = std::round(gy / px) * px;
                const float gw = std::round(s.w) / dpiScale;
                const float gh = std::round(s.h) / dpiScale;

                Inst it;
                it.rect[0] = gx;
                it.rect[1] = gy;
                it.rect[2] = gw;
                it.rect[3] = gh;
                it.prm[2] = opacity;
                it.prm[3] = (float)kGlyph;
                it.uv[0] = s.u0;
                it.uv[1] = s.v0;
                it.uv[2] = s.u1;
                it.uv[3] = s.v1;
                Premultiply(color, it.col);
                it.m0[0] = xf->a;
                it.m0[1] = xf->c;
                it.m0[2] = xf->e;
                it.m1[0] = xf->b;
                it.m1[1] = xf->d;
                it.m1[2] = xf->f;
                it.extra[2] = pixelScale;
                if (clip && !clip->rect.Empty()) {
                    it.clip[0] = clip->rect.x;
                    it.clip[1] = clip->rect.y;
                    it.clip[2] = clip->rect.w;
                    it.clip[3] = clip->rect.h;
                    it.extra[0] = clip->radius;
                }
                out->push_back(it);
            }
            penX += adv;
        }
        return S_OK;
    }
    IFACEMETHOD(DrawUnderline)(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) override {
        return S_OK;
    }
    IFACEMETHOD(DrawStrikethrough)(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*,
                                   IUnknown*) override {
        return S_OK;
    }
    IFACEMETHOD(DrawInlineObject)(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL,
                                  IUnknown*) override {
        return S_OK;
    }
};

} // namespace

void Renderer::ExecuteCmds(const DrawList& list, const Rect& clip) {
    if (!core_) return;

    std::vector<XF> xfStack;
    XF cur;

    std::vector<ClipState> clipStack;
    ClipState clipCur;
    clipCur.rect = clip;

    float layerOpacity = 1.f;
    std::vector<float> layerStack;

    std::vector<Inst> local;
    local.reserve(list.cmds.size() * 2);

    const float sc = Scale() > 0.f ? Scale() : 1.f;

    auto push = [&](Inst&& it) {
        stats_.drawCalls++;
        it.m0[0] = cur.a;
        it.m0[1] = cur.c;
        it.m0[2] = cur.e;
        it.m1[0] = cur.b;
        it.m1[1] = cur.d;
        it.m1[2] = cur.f;
        it.extra[2] = sc * cur.UniformScale();
        if (!clipCur.rect.Empty()) {
            it.clip[0] = clipCur.rect.x;
            it.clip[1] = clipCur.rect.y;
            it.clip[2] = clipCur.rect.w;
            it.clip[3] = clipCur.rect.h;
            it.extra[0] = clipCur.radius;
        }
        it.prm[2] *= layerOpacity;
        core_->Push(it);
    };

    for (size_t i = 0; i < list.cmds.size(); ++i) {
        const Cmd& k = list.cmds[i];

        switch (k.op) {
        case Op::PushTranslate: {
            xfStack.push_back(cur);
            cur.e += k.f[0];
            cur.f += k.f[1];
            break;
        }
        case Op::PushTransform: {
            xfStack.push_back(cur);
            const float sx = k.f[0], sy = k.f[1], px = k.f[2], py = k.f[3];
            XF s;
            s.a = sx;
            s.d = sy;
            s.e = px - sx * px;
            s.f = py - sy * py;
            // newM = S * cur
            XF n;
            n.a = s.a * cur.a;
            n.b = s.b * cur.a + s.d * cur.b;
            n.c = s.a * cur.c;
            n.d = s.b * cur.c + s.d * cur.d;
            n.e = s.a * cur.e + s.c * cur.f + s.e;
            n.f = s.b * cur.e + s.d * cur.f + s.f;
            cur = n;
            break;
        }
        case Op::PushRotate: {
            xfStack.push_back(cur);
            const float deg = k.f[0], px = k.f[1], py = k.f[2];
            const float rad = deg * 3.14159265358979f / 180.f;
            const float cs = std::cos(rad), sn = std::sin(rad);
            XF r;
            r.a = cs;
            r.b = sn;
            r.c = -sn;
            r.d = cs;
            r.e = px - cs * px + sn * py;
            r.f = py - sn * px - cs * py;
            XF n;
            n.a = r.a * cur.a + r.c * cur.b;
            n.b = r.b * cur.a + r.d * cur.b;
            n.c = r.a * cur.c + r.c * cur.d;
            n.d = r.b * cur.c + r.d * cur.d;
            n.e = r.a * cur.e + r.c * cur.f + r.e;
            n.f = r.b * cur.e + r.d * cur.f + r.f;
            cur = n;
            break;
        }
        case Op::PopTransform: {
            if (!xfStack.empty()) {
                cur = xfStack.back();
                xfStack.pop_back();
            }
            break;
        }
        case Op::PushClip: {
            clipStack.push_back(clipCur);
            const Rect sr = TransformRect(Rect(k.f[0], k.f[1], k.f[2], k.f[3]), cur);
            clipCur.rect = clipCur.rect.Empty() ? sr : clipCur.rect.Intersect(sr);
            clipCur.radius = 0.f;
            break;
        }
        case Op::PushClipRound: {
            clipStack.push_back(clipCur);
            const Rect sr = TransformRect(Rect(k.f[0], k.f[1], k.f[2], k.f[3]), cur);
            clipCur.rect = clipCur.rect.Empty() ? sr : clipCur.rect.Intersect(sr);
            clipCur.radius = k.f[4] * cur.UniformScale();
            break;
        }
        case Op::PopClip: {
            if (!clipStack.empty()) {
                clipCur = clipStack.back();
                clipStack.pop_back();
            }
            break;
        }
        case Op::PushLayer: {
            layerStack.push_back(layerOpacity);
            layerOpacity *= Clampf(k.f[0], 0.f, 1.f);
            break;
        }
        case Op::PopLayer: {
            if (!layerStack.empty()) {
                layerOpacity = layerStack.back();
                layerStack.pop_back();
            }
            break;
        }
        default:
            break;
        }

        switch (k.op) {
        case Op::FillRect: {
            float x0 = k.f[0], y0 = k.f[1];
            float x1 = k.f[0] + k.f[2], y1 = k.f[1] + k.f[3];
            // 线状填充（分隔线、进度条、底边）吸到设备像素边界，和描边用同一套吸附
            const float minSide = (std::min)(k.f[2], k.f[3]);
            if (minSide > 0.f && minSide <= 1.5f && k.f[2] > 0.f && k.f[3] > 0.f) {
                x0 = std::round(x0 * sc) / sc;
                x1 = std::round(x1 * sc) / sc;
                y0 = std::round(y0 * sc) / sc;
                y1 = std::round(y1 * sc) / sc;
                const float px = 1.f / sc;
                if (x1 - x0 < px) x1 = x0 + px;
                if (y1 - y0 < px) y1 = y0 + px;
            }
            Inst it;
            it.rect[0] = x0;
            it.rect[1] = y0;
            it.rect[2] = x1 - x0;
            it.rect[3] = y1 - y0;
            it.prm[2] = 1.f;
            it.prm[3] = (float)kBoxFill;
            Premultiply(k.color, it.col);
            push(std::move(it));
            break;
        }
        case Op::FillRound: {
            if (k.f[2] <= 0.f || k.f[3] <= 0.f) break;
            Inst it;
            it.rect[0] = k.f[0];
            it.rect[1] = k.f[1];
            it.rect[2] = k.f[2];
            it.rect[3] = k.f[3];
            it.prm[0] = k.f[4];
            it.prm[2] = 1.f;
            it.prm[3] = (float)kBoxFill;
            Premultiply(k.color, it.col);
            push(std::move(it));
            break;
        }
        case Op::StrokeRound: {
            const float sw = k.f[5] > 0.f ? k.f[5] : 1.f;
            const float swDev = std::round(sw * sc);
            const bool oddPx = std::fmod(swDev, 2.f) > 0.5f;
            const float l = SnapEdge(k.f[0], sc, oddPx);
            const float t = SnapEdge(k.f[1], sc, oddPx);
            const float r = SnapEdge(k.f[0] + k.f[2], sc, oddPx);
            const float b = SnapEdge(k.f[1] + k.f[3], sc, oddPx);
            Inst it;
            it.rect[0] = l;
            it.rect[1] = t;
            it.rect[2] = r - l;
            it.rect[3] = b - t;
            it.prm[0] = k.f[4];
            it.prm[1] = sw * 0.5f;
            it.prm[2] = 1.f;
            it.prm[3] = (float)kBoxStroke;
            Premultiply(k.color, it.col);
            push(std::move(it));
            break;
        }
        case Op::Shadow: {
            if (k.a >= shadowSpecs_.size()) break;
            const ShadowSpec& spec = shadowSpecs_[k.a];
            const float scale = k.f[5] > 0.f ? k.f[5] : 1.f;
            for (int n = 0; n < spec.count; ++n) {
                const ShadowLayer& L = spec.layers[n];
                if (L.color.a <= 0.f) continue;
                const float pad = (std::max)(0.5f, L.sigma * 2.f);
                Inst it;
                // 形状按 offset 挪，模糊半径交给着色器
                it.rect[0] = k.f[0] + L.dx - pad;
                it.rect[1] = k.f[1] + L.dy - pad;
                it.rect[2] = k.f[2] + pad * 2.f;
                it.rect[3] = k.f[3] + pad * 2.f;
                it.prm[0] = k.f[4] + pad;
                it.prm[2] = scale;
                it.prm[3] = (float)kShadow;
                it.extra[1] = L.sigma;
                Premultiply(L.color, it.col);
                push(std::move(it));
            }
            break;
        }
        case Op::Text: {
            IDWriteTextLayout* lay = LayoutOf(k.a);
            if (!lay) break;
            GlyphSink sink;
            sink.core = core_.get();
            sink.out = &local;
            sink.xf = &cur;
            sink.dpiScale = sc;
            sink.pixelScale = sc * cur.UniformScale();
            sink.opacity = layerOpacity;
            sink.color = k.color;
            sink.originX = k.f[0];
            sink.originY = k.f[1];
            sink.clip = &clipCur;
            local.clear();
            lay->Draw(nullptr, &sink, 0.f, 0.f);
            for (const Inst& it : local) core_->Push(it);
            break;
        }
        case Op::Line: {
            const float sw = k.f[4] > 0.f ? k.f[4] : 1.f;
            float x0 = k.f[0], y0 = k.f[1], x1 = k.f[2], y1 = k.f[3];
            // 细线吸到像素中心：分隔线、chevron 折线、图表线都是 1px。
            // 只吸水平/垂直线——斜线两端都吸到 X.5 会把走向改掉，
            // 滚动条箭头那种 4px 的小 chevron 会碎成两个点。
            if (sw * sc <= 1.5f) {
                const bool horiz = std::fabs(y1 - y0) < 1e-4f;
                const bool vert = std::fabs(x1 - x0) < 1e-4f;
                if (horiz) {
                    y0 = y1 = SnapEdge(y0, sc, true);
                } else if (vert) {
                    x0 = x1 = SnapEdge(x0, sc, true);
                }
            }
            Inst it;
            // rect 存包围盒，起点放 uv.zw：实例的 quad 只按 rect 外扩，
            // 宽高为 0 的 rect 会让 4px 的 chevron 只剩起点周围 3×3。
            // extra 前几位被裁剪和像素尺度占着，只有 uv 的 z/w 还空着。
            it.rect[0] = (std::min)(x0, x1);
            it.rect[1] = (std::min)(y0, y1);
            it.rect[2] = std::fabs(x1 - x0);
            it.rect[3] = std::fabs(y1 - y0);
            it.uv[0] = x1;
            it.uv[1] = y1;
            it.uv[2] = x0;
            it.uv[3] = y0;
            it.prm[1] = sw * 0.5f;
            it.prm[2] = 1.f;
            it.prm[3] = (float)kLine;
            Premultiply(k.color, it.col);
            push(std::move(it));
            break;
        }
        case Op::Underline: {
            const float w = k.f[5] > 0.f ? k.f[5] : 1.f;
            const float rad = k.f[4];
            const float inset = (std::min)(rad * 0.5f, 1.f);
            float x0 = std::round((k.f[0] + inset) * sc);
            float x1 = std::round((k.f[0] + k.f[2] - inset) * sc);
            const bool oddPx = std::fmod(std::round(sc), 2.f) > 0.5f;
            const float edge = SnapEdge(k.f[1] + k.f[3], sc, oddPx) * sc + 0.5f * sc;
            float y1 = std::round(edge);
            float y0 = std::round(edge - w * sc);
            if (x1 - x0 < 1.f || y1 - y0 < 1.f) break;
            // 按设备像素取整后转回内容坐标：这条线要和外侧 1px 边框严丝合缝
            XF inv;
            if (!cur.Invert(&inv)) break;
            const Point a = inv.Apply(x0 / sc, y0 / sc);
            const Point b = inv.Apply(x1 / sc, y1 / sc);
            Inst it;
            it.rect[0] = a.x;
            it.rect[1] = a.y;
            it.rect[2] = b.x - a.x;
            it.rect[3] = b.y - a.y;
            it.prm[2] = 1.f;
            it.prm[3] = (float)kBoxFill;
            Premultiply(k.color, it.col);
            push(std::move(it));
            break;
        }
        case Op::Circle: {
            if (k.f[2] <= 0.f) break;
            Inst it;
            it.rect[0] = k.f[0];
            it.rect[1] = k.f[1];
            it.prm[0] = k.f[2];
            it.prm[2] = 1.f;
            it.prm[3] = (float)kCircle;
            Premultiply(k.color, it.col);
            push(std::move(it));
            break;
        }
        case Op::Arc: {
            if (k.f[2] <= 0.f || k.f[5] <= 0.f) break;
            float from = k.f[3];
            float sweep = k.f[4];
            if (sweep < 0.f) {
                from += sweep;
                sweep = -sweep;
            }
            Inst it;
            it.rect[0] = k.f[0];
            it.rect[1] = k.f[1];
            it.uv[0] = from;
            it.uv[1] = sweep;
            it.prm[0] = k.f[2];
            it.prm[1] = k.f[5] * 0.5f;
            it.prm[2] = 1.f;
            it.prm[3] = (float)kArc;
            Premultiply(k.color, it.col);
            push(std::move(it));
            break;
        }
        case Op::Bitmap: {
            const Rect dest(k.f[0], k.f[1], k.f[2], k.f[3]);
            if (dest.Empty()) break;
            Rect px;
            float iw = 0.f, ih = 0.f;
            if (!ResolveImage(k.a, &px, &iw, &ih)) break;
            const float side = 1.f / (float)kImageSideNorm;
            Inst it;
            it.rect[0] = dest.x;
            it.rect[1] = dest.y;
            it.rect[2] = dest.w;
            it.rect[3] = dest.h;
            it.uv[0] = px.x * side;
            it.uv[1] = px.y * side;
            it.uv[2] = px.R() * side;
            it.uv[3] = px.B() * side;
            it.prm[0] = k.f[4];
            it.prm[2] = 1.f;
            it.prm[3] = (float)kBitmap;
            it.col[0] = it.col[1] = it.col[2] = it.col[3] = 1.f;
            push(std::move(it));
            break;
        }
        case Op::Backdrop: {
            const Rect dest(k.f[0], k.f[1], k.f[2], k.f[3]);
            if (dest.Empty()) break;
            const float op = k.f[5] <= 0.f ? 1.f : Clampf(k.f[5], 0.f, 1.f);
            const MaterialSpec* spec = (k.a < materials_.size()) ? &materials_[k.a].spec : nullptr;
            const MaterialSlot* slot = (k.a < materials_.size()) ? &materials_[k.a] : nullptr;

            if (spec && slot && slot->baked && spec->kind != MaterialKind::Solid) {
                // Mica 与 Acrylic 各有一张纹理，但铺法一样：uv 就是屏幕 DIP 占客户区的比例
                const Rect region = slot->region;
                if (!region.Empty()) {
                    const Rect hit = dest.Intersect(region);
                    if (!hit.Empty()) {
                        const float iw = Scale() / (float)pxW_;
                        const float ih = Scale() / (float)pxH_;
                        Inst it;
                        it.rect[0] = hit.x;
                        it.rect[1] = hit.y;
                        it.rect[2] = hit.w;
                        it.rect[3] = hit.h;
                        it.uv[0] = hit.x * iw;
                        it.uv[1] = hit.y * ih;
                        it.uv[2] = hit.R() * iw;
                        it.uv[3] = hit.B() * ih;
                        it.prm[0] = k.f[4];
                        it.prm[2] = op;
                        it.prm[3] = (float)(spec->kind == MaterialKind::Acrylic ? kAcrylic : kMaterial);
                        it.mat[0] = Clampf(spec->lumScale, 0.f, 8.f);
                        it.mat[1] = Clampf(spec->lumOffset, 0.f, 1.f);
                        it.mat[2] = Clampf(spec->tintOpacity, 0.f, 1.f);
                        it.mat[3] = spec->noiseOpacity;
                        it.tint[0] = spec->tint.r;
                        it.tint[1] = spec->tint.g;
                        it.tint[2] = spec->tint.b;
                        it.tint[3] = 1.f;
                        push(std::move(it));
                        break;
                    }
                }
            }
            // 没烘出来：退回纯色，位置和圆角不变，不能让控件塌掉
            if (spec) {
                Inst it;
                it.rect[0] = dest.x;
                it.rect[1] = dest.y;
                it.rect[2] = dest.w;
                it.rect[3] = dest.h;
                it.prm[0] = k.f[4];
                it.prm[2] = op;
                it.prm[3] = (float)kBoxFill;
                Color fb = spec->fallback;
                fb.a *= op;
                Premultiply(fb, it.col);
                push(std::move(it));
            }
            break;
        }
        default:
            break;
        }
    }

    // 容错：调用方少写了 Pop，把栈清干净（不影响已提交的实例）
    (void)layerStack;
}

} // namespace xgui
