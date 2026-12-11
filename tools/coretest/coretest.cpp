// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 新渲染核心的离屏验证：不经过 Renderer，直接用 RenderCore 画一屏，
// 检查 SDF 形状、字形图集、裁剪、变换、位图与模糊是否都还成立。

#include "d3d/RenderCore.h"

#include <dwrite_3.h>
#include <wincodec.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;
using namespace xgui;

namespace {

ComPtr<IDWriteFactory> g_dw;

Inst MakeBox(float x, float y, float w, float h, float radius, const Color& c, uint32_t kind,
             float strokeHalf = 0.f) {
    Inst it;
    it.rect[0] = x;
    it.rect[1] = y;
    it.rect[2] = w;
    it.rect[3] = h;
    it.prm[0] = radius;
    it.prm[1] = strokeHalf;
    it.prm[2] = 1.f;
    it.prm[3] = (float)kind;
    it.col[0] = c.r * c.a;
    it.col[1] = c.g * c.a;
    it.col[2] = c.b * c.a;
    it.col[3] = c.a;
    return it;
}

// 收集字形并把每个字形直接推进批次
struct GlyphSink : IDWriteTextRenderer {
    RenderCore* core = nullptr;
    std::vector<Inst>* batch = nullptr;
    Color color;
    float originX = 0.f, originY = 0.f;
    uint32_t baked = 0, failed = 0;

    // 收集器是栈对象，引用计数只做形式：Draw 期间不会被释放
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
    IFACEMETHOD(DrawGlyphRun)(void*, FLOAT baselineX, FLOAT baselineY,
                              DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN* run,
                              const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) override {
        const float em = run->fontEmSize;
        float penX = baselineX;
        for (UINT32 i = 0; i < run->glyphCount; ++i) {
            const UINT16 gi = run->glyphIndices[i];
            // 键要区分字体、字号、字形：字体指针做高位，em 量化到 1/8 像素
            uint64_t key = ((uint64_t)(uintptr_t)run->fontFace >> 4) * 0x9E3779B1ull;
            key ^= ((uint64_t)(uint32_t)(em * 8.f + 0.5f) << 40);
            key ^= (uint64_t)gi * 0x85EBCA6Bull;

            GlyphSprite s;
            if (!core->BakedGlyph(key, run->fontFace, gi, em, &s)) {
                ++failed;
                penX += run->glyphAdvances ? run->glyphAdvances[i] : em * 0.5f;
                continue;
            }
            ++baked;
            if (s.w > 0.f) {
                const float adv = run->glyphAdvances ? run->glyphAdvances[i] : em * 0.5f;
                const DWRITE_GLYPH_OFFSET go =
                    run->glyphOffsets ? run->glyphOffsets[i] : DWRITE_GLYPH_OFFSET{ 0.f, 0.f };
                const float bx = penX + go.advanceOffset;
                const float by = baselineY - go.ascenderOffset;
                Inst it;
                it.rect[0] = originX + bx + s.bearingX;
                it.rect[1] = originY + by + s.bearingY;
                it.rect[2] = s.w;
                it.rect[3] = s.h;
                it.prm[3] = (float)kGlyph;
                it.prm[2] = 1.f;
                it.uv[0] = s.u0;
                it.uv[1] = s.v0;
                it.uv[2] = s.u1;
                it.uv[3] = s.v1;
                it.col[0] = color.r * color.a;
                it.col[1] = color.g * color.a;
                it.col[2] = color.b * color.a;
                it.col[3] = color.a;
                batch->push_back(it);
            }
            penX += run->glyphAdvances ? run->glyphAdvances[i] : em * 0.5f;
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

struct TextJob {
    const wchar_t* text;
    float size;
    int weight;
    float x, y, w, h;
    bool centered;
    Color color;
};

} // namespace

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   (IUnknown**)g_dw.GetAddressOf()))) {
        printf("dwrite create failed\n");
        return 1;
    }

    RenderCore core;
    if (!core.Create(nullptr, false, 1084, 792, 96.f)) {
        printf("core create failed\n");
        return 2;
    }

    const Color kInk = Color::Hex(0xFF1A1A1A);
    const Color kInk2 = Color::Hex(0xFF5C5C5C);
    const Color kAccent = Color::Hex(0xFF0F6CBD);
    const Color kStroke = Color::Hex(0xFFE5E5E5);
    const Color kShadowInk = Color{ 0.f, 0.f, 0.f, 0.16f };

    std::vector<Inst> batch;

    // 窗口底
    batch.push_back(MakeBox(0, 0, 1084, 792, 0.f, Color::Hex(0xFFF3F3F3), kBoxFill));

    // 卡片：右下溢出屏幕
    const float cx = 240.f, cy = 40.f, cw = 900.f, ch = 820.f;
    Inst sh = MakeBox(cx - 6, cy - 6, cw + 12, ch + 12, 14.f, kShadowInk, kShadow);
    sh.extra[1] = 12.f;
    batch.push_back(sh);
    batch.push_back(MakeBox(cx, cy, cw, ch, 8.f, Color::Hex(0xFFF9F9F9), kBoxFill));
    batch.push_back(MakeBox(cx + 0.5f, cy + 0.5f, cw - 1.f, ch - 1.f, 8.f, kStroke, kBoxStroke, 0.5f));

    // 按钮
    batch.push_back(MakeBox(268, 168, 112, 32, 4.f, kAccent, kBoxFill));
    batch.push_back(MakeBox(392, 168, 112, 32, 4.f, Color::Hex(0xFFFFFFFF), kBoxFill));
    batch.push_back(MakeBox(392.5f, 168.5f, 111, 31, 4.f, Color::Hex(0xFFD6D6D6), kBoxStroke, 0.5f));

    // 圆、线、圆弧
    batch.push_back(MakeBox(560, 176, 0, 0, 0, kAccent, kCircle));
    batch[batch.size() - 1].rect[0] = 580.f;
    batch[batch.size() - 1].rect[1] = 184.f;
    batch[batch.size() - 1].prm[0] = 8.f;

    Inst line;
    line.rect[0] = 620; line.rect[1] = 184;
    line.uv[0] = 680; line.uv[1] = 184;
    line.prm[1] = 1.f;
    line.prm[3] = (float)kLine;
    line.col[0] = kInk2.r; line.col[1] = kInk2.g; line.col[2] = kInk2.b; line.col[3] = 1.f;
    batch.push_back(line);

    Inst arc;
    arc.rect[0] = 740; arc.rect[1] = 184;
    arc.prm[0] = 10.f; arc.prm[1] = 1.5f; arc.prm[3] = (float)kArc;
    arc.uv[0] = 0.f; arc.uv[1] = 270.f;
    arc.col[0] = kAccent.r; arc.col[1] = kAccent.g; arc.col[2] = kAccent.b; arc.col[3] = 1.f;
    batch.push_back(arc);

    // 文字
    const TextJob jobs[] = {
        { L"Direct3D 11 渲染核心", 28.f, 600, 268.f, 66.f, 700.f, 40.f, false, kInk },
        { L"SDF 形状 + 字形图集 + 单次 DrawInstanced", 14.f, 400, 268.f, 112.f, 700.f, 22.f,
          false, kInk2 },
        { L"确定", 14.f, 400, 268.f, 168.f, 112.f, 32.f, true, Color::Hex(0xFFFFFFFF) },
        { L"取消", 14.f, 400, 392.f, 168.f, 112.f, 32.f, true, kInk },
        { L"这一行文字是离屏烘进图集的字形，不是 DrawText。", 14.f, 400, 268.f, 224.f, 700.f,
          22.f, false, kInk },
        { L"English glyphs render through the same atlas: AVATAR WAVE Typography.", 14.f, 400,
          268.f, 252.f, 700.f, 22.f, false, kInk2 },
    };

    GlyphSink sink;
    sink.core = &core;
    sink.batch = &batch;

    for (const TextJob& j : jobs) {
        ComPtr<IDWriteTextFormat> fmt;
        if (FAILED(g_dw->CreateTextFormat(L"Microsoft YaHei UI", nullptr,
                                          (DWRITE_FONT_WEIGHT)j.weight, DWRITE_FONT_STYLE_NORMAL,
                                          DWRITE_FONT_STRETCH_NORMAL, j.size, L"", &fmt)))
            continue;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

        ComPtr<IDWriteTextLayout> lay;
        if (FAILED(g_dw->CreateTextLayout(j.text, (UINT32)wcslen(j.text), fmt.Get(), j.w, 1e6f,
                                          &lay)))
            continue;

        float ox = j.x, oy = j.y;
        if (j.centered) {
            DWRITE_TEXT_METRICS tm = {};
            if (SUCCEEDED(lay->GetMetrics(&tm))) {
                ox = j.x + (j.w - tm.width) * 0.5f;
                oy = j.y + (j.h - tm.height) * 0.5f;
            }
        }
        sink.color = j.color;
        sink.originX = ox;
        sink.originY = oy;
        lay->Draw(nullptr, &sink, 0.f, 0.f);
    }

    // 只留背景那一个实例，用来判断"单个最简单的实例能不能画出来"
    if (getenv("XGUICORE_ONLY_BG")) batch.resize(1);

    core.BeginFrame(Rect(0, 0, 1084, 792));
    for (const Inst& it : batch) core.Push(it);
    core.EndFrame();
    core.Present();

    auto t0 = std::chrono::steady_clock::now();
    core.SaveScenePng(L"coretest.png");
    auto t1 = std::chrono::steady_clock::now();
    (void)t1;

    const RenderCore::Stats& st = core.GetStats();
    printf("glyphs baked=%u fail=%u atlasFail=%u instances=%u draws=%u\n", sink.baked,
           sink.failed, core.GlyphFailCount(), st.instances, st.drawCalls);

    // 读回来统计：全透明说明管线根本没落笔，非零说明画了但颜色/alpha 不对
    std::vector<uint8_t> px;
    int rw = 0, rh = 0;
    if (core.ReadScene(&px, &rw, &rh)) {
        long opaque = 0, nonblack = 0;
        for (size_t i = 0; i + 3 < px.size(); i += 4) {
            if (px[i + 3] > 0) ++opaque;
            if (px[i] || px[i + 1] || px[i + 2]) ++nonblack;
        }
        printf("scene %dx%d alpha>0=%ld rgb!=0=%ld bgra0=%d,%d,%d,%d\n", rw, rh, opaque, nonblack,
               px[0], px[1], px[2], px[3]);
    }
    printf("saved coretest.png\n");
    return 0;
}
