// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Direct3D 11 渲染核心。
//
// 这一层只认识"实例"：每条绘制命令被翻译成一个 160 字节的 Inst，
// 全部塞进同一个 StructuredBuffer，最后一发 DrawInstanced(4, N) 画完。
// 圆角、描边、圆、线段、圆弧、软阴影都由像素着色器解析式求距离场，
// 文字在 CPU 侧烘进一张 R8 字形图集，位图与材质各占一张 BGRA 纹理。
//
// 没有 Direct2D，没有几何对象，没有笔刷对象，也没有每帧的状态切换。

#pragma once

#include "xgui/Types.h"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace xgui {

// 实例种类。数字进 Inst::prm.w，着色器里 switch。
enum InstKind : uint32_t {
    kBoxFill = 0,      // 圆角矩形填充（radius=0 就是直角）
    kBoxStroke = 1,    // 圆角矩形描边
    kCircle = 2,       // 实心圆
    kGlyph = 3,        // 字形图集，R8 采样
    kBitmap = 4,       // 位图图集，BGRA 采样
    kLine = 5,         // 线段，圆头
    kArc = 6,          // 圆弧，圆头
    kShadow = 7,       // 软阴影，距离场近似高斯
    kMaterial = 8,     // 材质成品（Mica 烘好的模糊图），带亮度/染色/噪点
    kAcrylic = 9,      // 控件级实时 backdrop，采样 t4
};

// 一个实例。字段设计成 4 分量一组，方便直接 memcpy 进 GPU，共 160 字节。
struct Inst {
    float rect[4] = {};    // x, y, w, h（内容坐标 DIP）
    float prm[4] = {};     // radius, strokeHalf, opacity, kind
    float col[4] = {};     // 预乘 RGBA
    float uv[4] = {};      // 图集坐标；线段放终点 xy，圆弧放起角、扫角
    float m0[4] = {};      // a, c, e, -    局部 x' = a*x + c*y + e
    float m1[4] = {};      // b, d, f, -    局部 y' = b*x + d*y + f
    float clip[4] = {};    // cx, cy, cw, ch（w<=0 表示无裁剪）
    float extra[4] = {};   // clipRadius, blurSigma, -, -
    float mat[4] = {};     // lumScale, lumOffset, tintOpacity, noiseOpacity
    float tint[4] = {};    // 染色 RGBA

    Inst() { m0[0] = m1[1] = 1.f; }
};

// 字形在屏幕上的落位
struct GlyphSprite {
    float u0 = 0.f, v0 = 0.f, u1 = 0.f, v1 = 0.f;   // 图集归一化坐标
    float w = 0.f, h = 0.f;                         // 物理像素
    float bearingX = 0.f, bearingY = 0.f;           // 相对基点的物理像素偏移
};

struct RenderCore {
    RenderCore();
    ~RenderCore();

    RenderCore(const RenderCore&) = delete;
    RenderCore& operator=(const RenderCore&) = delete;

    // ---- 生命周期 ----
    bool Create(HWND hwnd, bool comp, int pxW, int pxH, float dpi);
    bool Resize(int pxW, int pxH, float dpi);
    void Shutdown();
    bool Ready() const { return device_ != nullptr && sceneRTV_ != nullptr; }

    int PixelWidth() const { return pxW_; }
    int PixelHeight() const { return pxH_; }
    float Dpi() const { return dpi_; }
    float Scale() const { return dpi_ > 0.f ? dpi_ / 96.f : 1.f; }

    // ---- 帧 ----
    // dirty 给 DIP 矩形，只当 D3D 的 scissor 用：脏区外的片元直接不出。
    // 不做 CPU 端命令剔除——一个实例 160 字节，全量提交比逐条判包围盒便宜。
    void BeginFrame(const Rect& dirtyDip);
    void Push(const Inst& it) { batch_.push_back(it); }
    // 把已攒的实例发出去。Acrylic 要取"本帧之前"的画面，必须在它前面先落一次。
    void FlushBatch();
    void EndFrame();
    void Present();

    // 场景纹理上的一发全屏拷贝，给 Acrylic 快照用
    bool CopyScene(int l, int t, int w, int h, ID3D11Texture2D* dst);

    // ---- 字形图集 ----
    // fontKey 由调用方保证唯一（族名 + 字号 + 字重 + DPI）。
    bool BakedGlyph(uint64_t glyphKey, const void* opaqueFontFace, uint16_t glyphIndex,
                    float emPx, GlyphSprite* out);
    // 换字体 / 换 DPI 时整表重来
    void ClearGlyphAtlas();
    uint32_t GlyphCount() const { return (uint32_t)glyphs_.size(); }
    uint32_t GlyphFailCount() const { return glyphFail_; }

    // ---- 位图图集 ----
    // 返回一个 atlas 里的位置。同一 handle 重复调用命中缓存。
    // pixels 为 BGRA8，stride 为字节跨距（0 表示 w*4）。
    bool RegisterImage(uint32_t handle, const void* pixels, int w, int h, int stride,
                       Rect* outUVpx);
    bool ImageUV(uint32_t handle, Rect* outUVpx) const;
    void ClearImages();

    // ---- 材质纹理 ----
    // 一张与客户区等大的 BGRA 纹理，Mica 烘在这里；Acrylic 每帧覆写。
    bool EnsureMaterialTexture(int w, int h);
    ID3D11Texture2D* MaterialTexture() const { return matTex_.Get(); }
    ID3D11ShaderResourceView* MaterialSRV() const { return matSRV_.Get(); }
    // 把一张 BGRA 图贴进材质纹理
    bool UploadMaterial(const void* bgra, int w, int h, int stride, int dstX, int dstY);

    // Acrylic 用的第二张纹理：与客户区等大，每帧只重烘脏区，和 Mica 互不干扰。
    bool EnsureAcrylicTexture(int w, int h);
    bool UploadAcrylic(const void* bgra, int w, int h, int stride, int dstX, int dstY);

    // 把一团像素糊好后写进材质纹理（acrylic 为 true 时写 Acrylic 那张）
    bool BakeMaterialPass(ID3D11ShaderResourceView* src, int sw, int sh, float sigmaPx,
                          bool acrylic);

    // ---- 读回 ----
    bool ReadScene(std::vector<uint8_t>* bgra, int* w, int* h);
    bool ReadBackBuffer(UINT index, std::vector<uint8_t>* bgra);
    bool SaveScenePng(const wchar_t* path);
    UINT BackBufferCount() const { return backCount_; }

    // 高斯模糊（双 pass separable）。src 是要糊的场景区域，dst 由本层持有。
    // sigma 为物理像素。返回糊好的纹理，失败返回 nullptr。
    ID3D11ShaderResourceView* BlurTexture(ID3D11ShaderResourceView* src, int srcW, int srcH,
                                          float sigmaPx);

    struct Stats {
        uint32_t instances = 0;
        uint32_t drawCalls = 0;
        uint32_t batches = 0;
        double uploadMs = 0.0;
        double drawMs = 0.0;
    };
    const Stats& GetStats() const { return stats_; }
    void ResetStats() { stats_ = Stats{}; }

    ID3D11Device* Device() const { return device_.Get(); }
    ID3D11DeviceContext* Context() const { return ctx_.Get(); }
    // 当前场景纹理（Acrylic 的输入就是它）
    ID3D11ShaderResourceView* SceneSRV() const { return sceneSRV_.Get(); }

private:
    bool CreateDevice();
    bool CreateSwapchain(HWND hwnd, bool comp);
    bool CreateTargets();
    bool CreatePipeline();
    bool CreateStates();
    bool EnsureInstanceBuffer(size_t count);
    void BindPipeline(int pxW, int pxH, const Rect& scissorPx);
    bool SaveTexturePng(ID3D11Texture2D* tex, const wchar_t* path);

    // 字形图集的 shelf 分配
    bool AllocGlyphSlot(int w, int h, int* outX, int* outY);
    bool UploadGlyph(int x, int y, int w, int h, const uint8_t* r8);

    // 位图图集的 shelf 分配
    bool AllocImageSlot(int w, int h, int* outX, int* outY);
    bool CreateImageAtlas(int side);
    bool UploadImage(int x, int y, int w, int h, const void* bgra, int stride);

    // 模糊用的两张中转 RT
    bool EnsureBlurTargets(int w, int h);
    // 一次全屏双线性拷贝，用于把任意尺寸的源拉伸到目标
    bool BlitTo(ID3D11RenderTargetView* rtv, ID3D11ShaderResourceView* src, int tw, int th);

    HWND hwnd_ = nullptr;
    bool comp_ = false;
    int pxW_ = 0, pxH_ = 0;
    float dpi_ = 96.f;

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> compDevice_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> compVisual_;
    UINT backCount_ = 2;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_[2];

    Microsoft::WRL::ComPtr<ID3D11Texture2D> scene_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> sceneRTV_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> sceneSRV_;

    // 管线
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vs_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> ps_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> instBuf_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> instSRV_;
    size_t instCapacity_ = 0;
    Microsoft::WRL::ComPtr<ID3D11Buffer> globals_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampLinear_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampPoint_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> blendPremul_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> rast_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depthOff_;

    // 模糊管线的着色器
    Microsoft::WRL::ComPtr<ID3D11VertexShader> blurVS_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> blurPS_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> blurCB_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> blurA_, blurB_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> blurARTV_, blurBRTV_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> blurASRV_, blurBSRV_;
    int blurW_ = 0, blurH_ = 0;

    // 字形图集
    static constexpr int kAtlasSide = 2048;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> atlasTex_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> atlasSRV_;
    struct Shelf { int y = 0, h = 0, x = 0; };
    std::vector<Shelf> atlasShelves_;
    int atlasUsedH_ = 0;
    struct GlyphEntry {
        GlyphSprite sprite;
    };
    std::unordered_map<uint64_t, GlyphEntry> glyphs_;
    uint32_t glyphFail_ = 0;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;

    // 位图图集
    static constexpr int kImageSide = 2048;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> imgTex_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> imgSRV_;
    std::vector<Shelf> imgShelves_;
    int imgUsedH_ = 0;
    struct ImageEntry {
        Rect uvpx;   // 图集里的像素矩形
    };
    std::unordered_map<uint32_t, ImageEntry> images_;
    // 原始像素留一份：图集满了要整张重建
    struct ImageSource {
        int w = 0, h = 0;
        std::vector<uint8_t> bgra;
    };
    std::unordered_map<uint32_t, ImageSource> imageSrc_;

    // 材质纹理
    Microsoft::WRL::ComPtr<ID3D11Texture2D> matTex_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> matSRV_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> matRTV_;
    int matW_ = 0, matH_ = 0;
    bool hasMat_ = false;

    // Acrylic 纹理（与材质同尺寸规则，但独立一张，Mica 与面板可以同框）
    Microsoft::WRL::ComPtr<ID3D11Texture2D> acrTex_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> acrSRV_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> acrRTV_;
    int acrW_ = 0, acrH_ = 0;

    Microsoft::WRL::ComPtr<IWICImagingFactory> wic_;

    std::vector<Inst> batch_;
    std::vector<Inst> frameInst_;   // 本帧已提交的全部实例（整块重传用）
    Rect frameScissor_;
    Rect frameScissorPx_;
    bool frameOpen_ = false;
    bool frameDropped_ = false;
    float debugPad_ = 0.f;
    D3D11_MAPPED_SUBRESOURCE map_ = {};
    size_t mapOffset_ = 0;
    bool mapped_ = false;
    UINT CurrentBufferIndex();
    Stats stats_;
};

} // namespace xgui
