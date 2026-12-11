// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 渲染重构的垂直切片：完全绕开 Direct2D，只用 D3D11 + HLSL + DirectWrite。
//
// 证明三件事：
//   1. 圆角矩形 / 1px 描边 / 圆 / 线 全部用 SDF 在 pixel shader 里算，天然抗锯齿；
//   2. 文本用 IDWriteTextLayout 排好，再用 IDWriteGlyphRunAnalysis 把字形烘进图集，
//      以 quad 形式混进同一批 draw——DirectWrite 只管排版，不管像素；
//   3. 整屏所有形状 + 所有字形 = 1 次 DrawInstanced。
//
// 不创建窗口，离屏画完读回像素存 PNG，顺带打帧时间。

#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "windowscodecs.lib")

using Microsoft::WRL::ComPtr;

namespace {

const int kW = 1084;
const int kH = 792;
const float kDpi = 96.f;

// ---------------------------------------------------------------------------
// 实例：一个 quad = 一个形状或一个字形
//   64 字节，StructuredBuffer 里一行
// ---------------------------------------------------------------------------
struct Inst {
    float rect[4];    // x, y, w, h（DIP == px，96 DPI）
    float params[4];  // radius, strokeW, opacity, kind
    float color[4];   // 预乘 alpha
    float uv[4];      // 图集 u0,v0,u1,v1（形状用不到）
};
static_assert(sizeof(Inst) == 64, "instance must be 64 bytes");

struct Color {
    float r = 0, g = 0, b = 0, a = 1;
    static Color Hex(unsigned v, float alpha = 1.f) {
        return Color{ ((v >> 16) & 0xFF) / 255.f, ((v >> 8) & 0xFF) / 255.f, (v & 0xFF) / 255.f,
                      alpha };
    }
};

enum Kind : int { kFill = 0, kStroke = 1, kShadow = 2, kGlyph = 3 };

// ---------------------------------------------------------------------------
// 着色器
// ---------------------------------------------------------------------------
const char* kHlsl = R"(
cbuffer CB : register(b0) {
    float2 viewport;
    float2 pad0;
};

struct Inst {
    float4 rect;
    float4 params;   // radius, strokeW, opacity, kind
    float4 color;    // premultiplied
    float4 uv;
};

StructuredBuffer<Inst> insts : register(t0);
Texture2D<float> atlas : register(t1);
SamplerState smp : register(s0);

struct VSOut {
    float4 pos   : SV_POSITION;
    float2 local : TEXCOORD0;   // 相对 quad 中心，像素
    float2 tex   : TEXCOORD1;   // 0..1
    nointerpolation uint iid : IID;
};

// 有符号距离：圆角矩形。p 相对中心，b 半宽高，r 圆角
float sdRoundBox(float2 p, float2 b, float r) {
    float2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

VSOut VSMain(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    Inst it = insts[iid];
    float2 c = float2(vid & 1, (vid >> 1) & 1);
    float2 p = it.rect.xy + c * it.rect.zw;

    VSOut o;
    o.pos = float4(p.x / viewport.x * 2.0 - 1.0,
                   1.0 - p.y / viewport.y * 2.0, 0.0, 1.0);
    o.local = (c - 0.5) * it.rect.zw;
    o.tex = c;
    o.iid = iid;
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    Inst it = insts[i.iid];
    float4 col = it.color;
    float kind = it.params.w;

    // 字形：直接从图集取样集
    if (kind > 2.5) {
        float a = atlas.Sample(smp, lerp(it.uv.xy, it.uv.zw, i.tex)).r;
        a *= it.params.z;
        return float4(col.rgb * a, col.a * a);
    }

    float2 half = it.rect.zw * 0.5;
    float r = clamp(it.params.x, 0.0, min(half.x, half.y));
    float d = sdRoundBox(i.local, half, r);

    // 阴影：把边挪到外面再按 blur 摊开，近似高斯的外沿
    if (kind > 1.5) {
        float blur = max(it.params.y, 1.0);
        float cov = saturate(0.5 - d / (blur * 2.0));
        cov *= cov;                       // 二次，中心更实、边缘更薄
        return float4(col.rgb * cov, col.a * cov);
    }

    // 描边：距离取绝对值再减半线宽
    if (kind > 0.5) d = abs(d) - max(it.params.y, 0.5) * 0.5;

    // 抗锯齿：d 除以它自己的每像素变化率，得到"离边缘几个像素"
    float aa = max(fwidth(d), 1e-4);
    float cov = saturate(0.5 - d / aa);
    float a = col.a * cov * it.params.z;
    return float4(col.rgb * cov * it.params.z, a);
}
)";

// ---------------------------------------------------------------------------
// 文本：收集 glyph run，烘图集
// ---------------------------------------------------------------------------
struct RunCopy {
    ComPtr<IDWriteFontFace> face;
    float emSize = 0.f;
    float baselineX = 0.f, baselineY = 0.f;
    std::vector<UINT16> indices;
    std::vector<float> advances;
    std::vector<DWRITE_GLYPH_OFFSET> offsets;
    UINT32 bidiLevel = 0;
    BOOL sideways = FALSE;
};

class GlyphCollector : public IDWriteTextRenderer {
public:
    std::vector<RunCopy> runs;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteTextRenderer) ||
            riid == __uuidof(IDWritePixelSnapping)) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n = InterlockedDecrement(&ref_);
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* v) override {
        *v = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* m) override {
        *m = DWRITE_MATRIX{ 1.f, 0.f, 0.f, 1.f, 0.f, 0.f };
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* v) override {
        *v = 1.f;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT bx, FLOAT by, DWRITE_MEASURING_MODE,
                                           const DWRITE_GLYPH_RUN* run,
                                           const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) override {
        if (!run || run->glyphCount == 0) return S_OK;
        RunCopy c;
        c.face = run->fontFace;
        c.emSize = run->fontEmSize;
        c.baselineX = bx;
        c.baselineY = by;
        c.bidiLevel = run->bidiLevel;
        c.sideways = run->isSideways;
        // glyph 指针只在回调内有效，必须拷出来
        c.indices.assign(run->glyphIndices, run->glyphIndices + run->glyphCount);
        c.advances.assign(run->glyphAdvances, run->glyphAdvances + run->glyphCount);
        DWRITE_GLYPH_OFFSET zero{ 0.f, 0.f };
        for (UINT32 i = 0; i < run->glyphCount; ++i)
            c.offsets.push_back(run->glyphOffsets ? run->glyphOffsets[i] : zero);
        runs.push_back(std::move(c));
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*,
                                             IUnknown*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*,
                                                 IUnknown*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL,
                                               BOOL, IUnknown*) override { return S_OK; }

private:
    LONG ref_ = 1;
};

// 图集里的一条字形
struct GlyphEntry {
    int ax = 0, ay = 0;   // 图集内的像素位置
    int tw = 0, th = 0;   // 位图宽高（ClearType 下 tw 是 3 倍子像素宽）
    int bearingX = 0, bearingY = 0;   // 相对 baseline origin 的左上角
};

// ---------------------------------------------------------------------------
// 图集：单页 R8，shelf packing
// ---------------------------------------------------------------------------
class GlyphAtlas {
public:
    bool Init(int w, int h) {
        w_ = w;
        h_ = h;
        data_.assign((size_t)w * h, 0);
        shelfY_ = 0;
        shelfH_ = 0;
        penX_ = 0;
        return true;
    }

    // 返回是否还有空间
    bool Insert(const std::vector<uint8_t>& gray, int gw, int gh, GlyphEntry* out) {
        if (gw <= 0 || gh <= 0) return true;
        if (penX_ + gw > w_) {              // 换一行
            shelfY_ += shelfH_;
            shelfH_ = 0;
            penX_ = 0;
        }
        if (shelfY_ + gh > h_) return false;
        for (int y = 0; y < gh; ++y)
            std::memcpy(&data_[(size_t)(shelfY_ + y) * w_ + penX_], &gray[(size_t)y * gw], gw);
        out->ax = penX_;
        out->ay = shelfY_;
        out->tw = gw;
        out->th = gh;
        penX_ += gw + 1;                     // 1px 间隙，避免线性采样串色
        shelfH_ = (std::max)(shelfH_, gh);
        return true;
    }

    int W() const { return w_; }
    int H() const { return h_; }
    const uint8_t* Data() const { return data_.data(); }
    size_t Bytes() const { return data_.size(); }

private:
    int w_ = 0, h_ = 0;
    int shelfY_ = 0, shelfH_ = 0, penX_ = 0;
    std::vector<uint8_t> data_;
};

// ---------------------------------------------------------------------------
// 场景构建
// ---------------------------------------------------------------------------
struct Builder {
    std::vector<Inst> list;

    void Shape(float x, float y, float w, float h, float radius, Color c, int kind = kFill,
               float strokeW = 0.f, float opacity = 1.f) {
        Inst k{};
        k.rect[0] = x; k.rect[1] = y; k.rect[2] = w; k.rect[3] = h;
        k.params[0] = radius; k.params[1] = strokeW; k.params[2] = opacity;
        k.params[3] = (float)kind;
        k.color[0] = c.r * c.a; k.color[1] = c.g * c.a; k.color[2] = c.b * c.a; k.color[3] = c.a;
        list.push_back(k);
    }

    void Glyph(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
               Color c, float opacity) {
        Inst k{};
        k.rect[0] = x; k.rect[1] = y; k.rect[2] = w; k.rect[3] = h;
        k.params[3] = kGlyph;
        k.params[2] = opacity;
        k.color[0] = c.r * c.a; k.color[1] = c.g * c.a; k.color[2] = c.b * c.a; k.color[3] = c.a;
        k.uv[0] = u0; k.uv[1] = v0; k.uv[2] = u1; k.uv[3] = v1;
        list.push_back(k);
    }
};

} // namespace

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // ---- 设备 ----
    D3D11_CREATE_DEVICE_FLAG flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL fl[] = { D3D_FEATURE_LEVEL_11_0 };
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, fl, 1,
                                   D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, fl, 1,
                               D3D11_SDK_VERSION, &dev, nullptr, &ctx);
        if (FAILED(hr)) {
            printf("device failed 0x%08lX\n", (unsigned long)hr);
            return 1;
        }
        printf("using WARP\n");
    }

    // ---- 离屏渲染目标 ----
    D3D11_TEXTURE2D_DESC td{};
    td.Width = kW; td.Height = kH; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> rtTex;
    if (FAILED(dev->CreateTexture2D(&td, nullptr, &rtTex))) return 2;
    ComPtr<ID3D11RenderTargetView> rtv;
    if (FAILED(dev->CreateRenderTargetView(rtTex.Get(), nullptr, &rtv))) return 2;

    // ---- DirectWrite ----
    ComPtr<IDWriteFactory> dw;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   (IUnknown**)dw.GetAddressOf())))
        return 3;

    // ---- 编译着色器 ----
    ComPtr<ID3DBlob> vsBlob, psBlob, err;
    UINT cf = D3DCOMPILE_OPTIMIZATION_LEVEL3;
    if (FAILED(D3DCompile(kHlsl, strlen(kHlsl), "slice", nullptr, nullptr, "VSMain", "vs_5_0", cf,
                          0, &vsBlob, &err))) {
        printf("VS: %s\n", err ? (const char*)err->GetBufferPointer() : "?");
        return 4;
    }
    if (FAILED(D3DCompile(kHlsl, strlen(kHlsl), "slice", nullptr, nullptr, "PSMain", "ps_5_0", cf,
                          0, &psBlob, &err))) {
        printf("PS: %s\n", err ? (const char*)err->GetBufferPointer() : "?");
        return 4;
    }
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    dev->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &vs);
    dev->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &ps);

    ComPtr<ID3D11InputLayout> layout;   // 全程序生成顶点，不用输入布局
    ComPtr<ID3D11SamplerState> smp;
    {
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        dev->CreateSamplerState(&sd, &smp);
    }

    // 三角形条带没有可靠朝向，直接关掉剔除
    ComPtr<ID3D11RasterizerState> rs;
    {
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.DepthClipEnable = TRUE;
        dev->CreateRasterizerState(&rd, &rs);
    }

    // 预乘 alpha 混合，一次建好
    ComPtr<ID3D11BlendState> bs;
    {
        D3D11_BLEND_DESC bd{};
        bd.RenderTarget[0].BlendEnable = TRUE;
        bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
        bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
        bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        dev->CreateBlendState(&bd, &bs);
    }

    // ---- 字形图集：先收集整份场景里要用的字 ----
    GlyphAtlas atlas;
    atlas.Init(1024, 1024);
    std::unordered_map<uint64_t, GlyphEntry> glyphs;

    struct TextJob {
        std::wstring text;
        std::wstring family;
        float size;
        int weight;
        float x, y, w, h;   // 目标矩形
        bool centered;      // true = 在这块矩形里居中
        Color color;
    };

    Builder b;
    std::vector<TextJob> jobs;

    const Color kBg = Color::Hex(0xF3F3F3);
    const Color kCard = Color::Hex(0xF9F9F9);
    const Color kStrokeC = Color::Hex(0xE5E5E5);
    const Color kInk = Color::Hex(0x1B1B1B);
    const Color kInk2 = Color::Hex(0x616161);
    const Color kAccent = Color::Hex(0x0F6CBD);

    // 背景
    b.Shape(0, 0, (float)kW, (float)kH, 0.f, kBg);
    // 卡片（右侧和下侧故意溢出）
    const float cx = 240.f, cy = 40.f;
    const float cw = kW - cx + 8.f, ch = kH - cy + 8.f;
    b.Shape(cx - 6, cy - 6, cw + 12, ch + 12, 14.f, Color{ 0, 0, 0, 0.14f }, kShadow, 12.f);
    b.Shape(cx, cy, cw, ch, 8.f, kCard);
    b.Shape(cx, cy, cw, ch, 8.f, kStrokeC, kStroke, 1.f);

    // 标题与副标题
    jobs.push_back({ L"Direct3D 11 渲染切片", L"Microsoft YaHei UI", 28.f, 600, 268.f, 66.f,
                     700.f, 40.f, false, kInk });
    jobs.push_back({ L"SDF 形状 + DirectWrite 字形图集 + 单次 DrawInstanced",
                     L"Microsoft YaHei UI", 14.f, 400, 268.f, 112.f, 700.f, 22.f, false, kInk2 });

    // 按钮
    const float by = 168.f;
    b.Shape(268.f, by, 112.f, 32.f, 4.f, kAccent);
    b.Shape(392.f, by, 112.f, 32.f, 4.f, Color::Hex(0xFFFFFF));
    b.Shape(392.f, by, 112.f, 32.f, 4.f, Color::Hex(0xD6D6D6), kStroke, 1.f);
    jobs.push_back({ L"确定", L"Microsoft YaHei UI", 14.f, 400, 268.f, by, 112.f, 32.f, true,
                     Color::Hex(0xFFFFFF) });
    jobs.push_back({ L"取消", L"Microsoft YaHei UI", 14.f, 400, 392.f, by, 112.f, 32.f, true,
                     kInk });

    // 正文
    jobs.push_back({ L"这一行文字是离屏烘进图集的字形，不是 DrawText。",
                     L"Microsoft YaHei UI", 14.f, 400, 268.f, 224.f, 700.f, 22.f, false, kInk });
    jobs.push_back({ L"English glyphs render through the same atlas: AVATAR WAVE Typography.",
                     L"Microsoft YaHei UI", 14.f, 400, 268.f, 252.f, 700.f, 22.f, false, kInk2 });

    // ---- 把文字排出来并烘字形 ----
    int atlasFail = 0;
    int glyphCount = 0;
    for (const auto& job : jobs) {
        ComPtr<IDWriteTextFormat> fmt;
        if (FAILED(dw->CreateTextFormat(job.family.c_str(), nullptr,
                                        job.weight >= 600 ? DWRITE_FONT_WEIGHT_SEMI_BOLD
                                                          : DWRITE_FONT_WEIGHT_NORMAL,
                                        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                        job.size, L"", &fmt))) {
            printf("CreateTextFormat failed for %ls\n", job.family.c_str());
            continue;
        }
        ComPtr<IDWriteTextLayout> lay;
        if (FAILED(dw->CreateTextLayout(job.text.c_str(), (UINT32)job.text.size(), fmt.Get(),
                                        1e6f, 1e6f, &lay))) {
            printf("CreateTextLayout failed\n");
            continue;
        }

        GlyphCollector* gc = new GlyphCollector();
        HRESULT hd = lay->Draw(nullptr, gc, 0.f, 0.f);

        // 居中：按 layout 实测宽高在目标矩形里摆
        float ox0 = job.x, oy0 = job.y;
        if (job.centered) {
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(lay->GetMetrics(&tm))) {
                ox0 = job.x + (job.w - tm.width) * 0.5f;
                oy0 = job.y + (job.h - tm.height) * 0.5f;
            }
        }

        for (const auto& run : gc->runs) {
            float penX = run.baselineX;
            for (UINT32 i = 0; i < run.indices.size(); ++i) {
                const UINT16 gi = run.indices[i];
                // key：字体指针 + 字号 + 字重 + 字形号
                uint64_t key = ((uint64_t)(uintptr_t)run.face.Get() >> 4) * 1315423911ull;
                key ^= (uint64_t)(int)(run.emSize * 64.f) << 40;
                key ^= (uint64_t)gi * 0x9E3779B1ull;

                auto it = glyphs.find(key);
                GlyphEntry ge;
                if (it != glyphs.end()) {
                    ge = it->second;
                } else {
                    DWRITE_GLYPH_RUN one{};
                    one.fontFace = run.face.Get();
                    one.fontEmSize = run.emSize;
                    one.glyphCount = 1;
                    one.glyphIndices = &run.indices[i];
                    one.glyphAdvances = &run.advances[i];
                    DWRITE_GLYPH_OFFSET offZero{ 0.f, 0.f };
                    one.glyphOffsets = &offZero;
                    one.bidiLevel = 0;
                    one.isSideways = FALSE;

                    ComPtr<IDWriteGlyphRunAnalysis> ga;
                    HRESULT hga = E_FAIL;
                    {
                        const DWRITE_RENDERING_MODE modes[] = {
                            DWRITE_RENDERING_MODE_DEFAULT, DWRITE_RENDERING_MODE_NATURAL,
                            DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                            DWRITE_RENDERING_MODE_GDI_CLASSIC, DWRITE_RENDERING_MODE_ALIASED
                        };
                        for (auto m : modes) {
                            hga = dw->CreateGlyphRunAnalysis(&one, 1.f, nullptr, m,
                                                             DWRITE_MEASURING_MODE_NATURAL, 0.f, 0.f,
                                                             &ga);
                            if (SUCCEEDED(hga)) break;
                        }
                    }
                    if (FAILED(hga)) {
                        if (glyphCount < 4)
                            printf("GA fail hr=0x%08lX gi=%u em=%.2f adv=%.3f n=%u gc=%u\n",
                                   (unsigned long)hga, gi, run.emSize, run.advances[i],
                                   run.indices.size(), run.face ? run.face->GetGlyphCount() : 0u);
                        penX += run.advances[i];
                        continue;
                    }
                    RECT rc{};
                    if (FAILED(ga->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &rc))) {
                        if (glyphCount < 3) printf("bounds fail gi=%u\n", gi);
                        penX += run.advances[i];
                        continue;
                    }
                    const int tw = rc.right - rc.left, th = rc.bottom - rc.top;
                    if (glyphCount < 3) printf("gi=%u bounds=%ld,%ld-%ld,%ld (%dx%d)\n", gi,
                                               rc.left, rc.top, rc.right, rc.bottom, tw, th);
                    if (tw <= 0 || th <= 0) {   // 空格
                        penX += run.advances[i];
                        continue;
                    }
                    std::vector<uint8_t> raw((size_t)tw * th * 3);
                    if (FAILED(ga->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &rc,
                                                      raw.data(), (UINT32)raw.size()))) {
                        penX += run.advances[i];
                        continue;
                    }
                    // ClearType 三个子像素合成一个灰度：取最大值，笔画才够实。
                    // 取平均会把细笔画一起摊淡。
                    std::vector<uint8_t> gray((size_t)tw * th);
                    for (size_t p = 0; p < gray.size(); ++p) {
                        const int mx = (std::max)({ (int)raw[p * 3], (int)raw[p * 3 + 1],
                                                    (int)raw[p * 3 + 2] });
                        gray[p] = (uint8_t)mx;
                    }
                    ge.bearingX = rc.left;
                    ge.bearingY = rc.top;
                    if (!atlas.Insert(gray, tw, th, &ge)) ++atlasFail;
                    glyphs[key] = ge;
                    ++glyphCount;
                }

                // 落位：baseline 推进 + 字形偏移 + 位图 bearing
                const float ox = penX + run.offsets[i].advanceOffset;
                const float oy = run.baselineY - run.offsets[i].ascenderOffset;
                const float gw = (float)ge.tw;   // bounds 给的就是物理宽度
                if (ge.tw > 0) {
                    // 图集里的字形是按整像素烘的，落位也吸到整像素，
                    // 否则线性采样会把笔画边缘摊虚
                    const float px = std::floor(ox0 + ox + (float)ge.bearingX + 0.5f);
                    const float py = std::floor(oy0 + oy + (float)ge.bearingY + 0.5f);
                    b.Glyph(px, py, gw, (float)ge.th,
                            (float)ge.ax / atlas.W(), (float)ge.ay / atlas.H(),
                            (float)(ge.ax + ge.tw) / atlas.W(),
                            (float)(ge.ay + ge.th) / atlas.H(), job.color, 1.f);
                }
                penX += run.advances[i];
            }
        }
        gc->Release();
    }

    printf("glyphs baked=%d atlasFail=%d instances=%zu\n", glyphCount, atlasFail, b.list.size());

    // ---- 图集上传 ----
    ComPtr<ID3D11Texture2D> atlasTex;
    {
        D3D11_TEXTURE2D_DESC ad{};
        ad.Width = atlas.W(); ad.Height = atlas.H(); ad.MipLevels = 1; ad.ArraySize = 1;
        ad.Format = DXGI_FORMAT_R8_UNORM;
        ad.SampleDesc.Count = 1;
        ad.Usage = D3D11_USAGE_IMMUTABLE;
        ad.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{};
        sd.pSysMem = atlas.Data();
        sd.SysMemPitch = (UINT)atlas.W();
        if (FAILED(dev->CreateTexture2D(&ad, &sd, &atlasTex))) return 5;
    }
    ComPtr<ID3D11ShaderResourceView> atlasSRV;
    dev->CreateShaderResourceView(atlasTex.Get(), nullptr, &atlasSRV);

    // ---- 实例缓冲 ----
    const UINT instCount = (UINT)b.list.size();
    D3D11_BUFFER_DESC ibd{};
    ibd.ByteWidth = instCount * sizeof(Inst);
    ibd.Usage = D3D11_USAGE_DYNAMIC;
    ibd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ibd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ibd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    ibd.StructureByteStride = sizeof(Inst);
    D3D11_SUBRESOURCE_DATA isd{};
    isd.pSysMem = b.list.data();
    ComPtr<ID3D11Buffer> ib;
    if (FAILED(dev->CreateBuffer(&ibd, &isd, &ib))) return 6;
    ComPtr<ID3D11ShaderResourceView> ibSRV;
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_UNKNOWN;
        sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        sd.Buffer.FirstElement = 0;
        sd.Buffer.NumElements = instCount;
        dev->CreateShaderResourceView(ib.Get(), &sd, &ibSRV);
    }

    // ---- 常量缓冲 ----
    struct CB {
        float viewport[2];
        float pad[2];
    } cb{ { (float)kW, (float)kH }, { 0, 0 } };
    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(CB);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ComPtr<ID3D11Buffer> cbuf;
    dev->CreateBuffer(&cbd, nullptr, &cbuf);

    // ---- 画 ----
    const float clear[4] = { 0.f, 0.f, 0.f, 0.f };
    D3D11_VIEWPORT vp{ 0.f, 0.f, (float)kW, (float)kH, 0.f, 1.f };

    ID3D11ShaderResourceView* srvs[2] = { ibSRV.Get(), atlasSRV.Get() };

    auto frame = [&]() {
        ctx->ClearRenderTargetView(rtv.Get(), clear);
        ctx->OMSetRenderTargets(1, rtv.GetAddressOf(), nullptr);
        ctx->RSSetViewports(1, &vp);
        ctx->RSSetState(rs.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(ctx->Map(cbuf.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            std::memcpy(m.pData, &cb, sizeof(cb));
            ctx->Unmap(cbuf.Get(), 0);
        }
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ctx->VSSetShader(vs.Get(), nullptr, 0);
        ctx->PSSetShader(ps.Get(), nullptr, 0);
        ctx->VSSetConstantBuffers(0, 1, cbuf.GetAddressOf());
        ctx->PSSetConstantBuffers(0, 1, cbuf.GetAddressOf());
        ctx->VSSetShaderResources(0, 2, srvs);
        ctx->PSSetShaderResources(0, 2, srvs);
        ctx->PSSetSamplers(0, 1, smp.GetAddressOf());
        const float ones[4] = { 1, 1, 1, 1 };
        ctx->OMSetBlendState(bs.Get(), ones, 0xFFFFFFFF);
        // 一个 draw call 画完全部
        ctx->DrawInstanced(4, instCount, 0, 0);
        ctx->Flush();
    };

    frame();   // 预热

    const int kFrames = 100;
    auto t0 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < kFrames; ++i) frame();
    auto t1 = std::chrono::high_resolution_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / kFrames;
    printf("draw: %.3f ms/frame  (instances=%u, draw calls=1)\n", ms, instCount);

    // ---- 读回 ----
    D3D11_TEXTURE2D_DESC sd2 = td;
    sd2.Usage = D3D11_USAGE_STAGING;
    sd2.BindFlags = 0;
    sd2.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> stage;
    if (FAILED(dev->CreateTexture2D(&sd2, nullptr, &stage))) return 7;
    ctx->CopyResource(stage.Get(), rtTex.Get());
    ctx->Flush();
    D3D11_MAPPED_SUBRESOURCE mp{};
    if (FAILED(ctx->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &mp))) return 8;
    std::vector<uint8_t> pixels((size_t)kW * kH * 4);
    for (int y = 0; y < kH; ++y)
        std::memcpy(&pixels[(size_t)y * kW * 4], (const uint8_t*)mp.pData + (size_t)y * mp.RowPitch,
                    (size_t)kW * 4);
    ctx->Unmap(stage.Get(), 0);

    // ---- 存 PNG ----
    {
        ComPtr<IWICImagingFactory> wic;
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                         IID_PPV_ARGS(&wic));
        ComPtr<IWICStream> st;
        wic->CreateStream(&st);
        st->InitializeFromFilename(L"slice.png", GENERIC_WRITE);
        ComPtr<IWICBitmapEncoder> enc;
        wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc);
        enc->Initialize(st.Get(), WICBitmapEncoderNoCache);
        ComPtr<IWICBitmapFrameEncode> fr;
        enc->CreateNewFrame(&fr, nullptr);
        fr->Initialize(nullptr);
        fr->SetSize(kW, kH);
        WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
        fr->SetPixelFormat(&pf);
        fr->WritePixels(kH, kW * 4, (UINT)pixels.size(), pixels.data());
        fr->Commit();
        enc->Commit();
    }

    printf("saved slice.png\n");
    return 0;
}
