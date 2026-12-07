// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 渲染器：D3D11 + DXGI 合成交换链 + DirectComposition + ID2D1DeviceContext。
// 一块跨帧保留的场景位图（layer），只重绘脏区，再把脏区拷进后备缓冲。

#pragma once

#include "xgui/Export.h"
#include "xgui/Types.h"
#include "xgui/DrawList.h"
#include "xgui/Materials/Material.h"
#include "xgui/ShadowTypes.h"

#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace xgui {

struct TextSpec {
    std::wstring family = L"Microsoft YaHei UI";
    float size = 14.f;
    int weight = 400;             // 400 regular / 600 semibold
    bool wrap = false;
    bool ellipsis = false;        // 单行超出宽度时用 … 收尾（TextBlock 的 TextTrimming）
    float lineHeight = 0.f;       // DIP，0 表示用字体默认
    float letterSpacing = 0.f;    // DIP
    int align = 0;                // 0 left / 1 center / 2 right
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // 绑定窗口。useComp 为 true 时走 DirectComposition + 合成交换链（per-pixel alpha）。
    bool InitWindow(HWND hwnd, bool useComp = true);
    // 离屏模式：不建交换链，场景位图即画布，供自检与截图。
    bool InitOffscreen(int pixelW, int pixelH, float dpi = 96.f);

    void Resize(int pixelW, int pixelH, float dpi);
    bool Ready() const { return scene_ != nullptr; }

    float Dpi() const { return dpi_; }
    float Scale() const { return dpi_ / 96.f; }     // DIP → 物理像素
    Size PixelSize() const { return Size{ (float)pxW_, (float)pxH_ }; }
    // 客户区 DIP 尺寸
    Rect ClientRect() const { return Rect(0.f, 0.f, pxW_ / Scale(), pxH_ / Scale()); }

    // ---- 资源注册（每帧可反复调用，命中返回同一句柄）----
    uint32_t AddText(const std::wstring& text, const TextSpec& spec, float maxWidth = 1e6f);
    // 系统里有没有这个字体族（图标字体按平台回落时要用）
    bool HasFontFamily(const wchar_t* family) const;
    // 把 TTF/OTF 挂成一个私有字体集合（不装进系统）。图标字体走这条路，跨系统版本一致。
    // 可以挂多套（Regular / Filled），族名各不相同，按族名取用。
    bool LoadFontFile(const std::wstring& path);
    // 私有字体集合里的族名（最近一次加载成功的）
    const std::wstring& LoadedFontFamily() const { return privateFamily_; }
    // 按源文件路径查族名（没加载过返回空）
    const std::wstring& FamilyOfFile(const std::wstring& path) const;
    // 这个族名是不是我们挂进来的私有集合
    bool IsPrivateFamily(const std::wstring& family) const;
    uint32_t AddShadow(const ShadowSpec& spec);
    // ---- 材质（Mica / MicaAlt / Acrylic）----
    // 规格按参数哈希缓存，同一套参数反复注册返回同一个句柄，和 AddShadow 一个套路。
    static constexpr uint32_t kNoMaterial = 0xFFFFFFFFu;
    uint32_t AddMaterial(const MaterialSpec& spec);
    const MaterialSpec* MaterialOf(uint32_t id) const;

    // Mica 作为窗口基础层：每帧先铺在脏区下面，Acrylic 也就能糊到它。
    // 传 kNoMaterial 关掉，画廊自己画底色。
    void SetBackdrop(uint32_t material);
    uint32_t Backdrop() const { return backdrop_; }
    // 窗口激活态。规范要求 Mica 在非激活时退回中性色（不掺壁纸色）。
    void SetBackdropActive(bool active);
    bool BackdropActive() const { return backdropActive_; }
    // 主题或壁纸变了：所有烘焙作废，下一帧重来。
    void InvalidateMaterials();

    // 图片：按路径解码一次，返回句柄；同一路径重复调用命中缓存。
    uint32_t AddImageFile(const std::wstring& path);
    // 内存里的 BGRA 像素（自绘缩略图、图标位图）
    uint32_t AddImagePixels(const void* bgra, int w, int h, int stride = 0);
    // 原始像素尺寸（DIP）。句柄无效返回 false。
    bool ImageSize(uint32_t handle, float* w, float* h) const;
    // 该阴影规格需要外扩多少才能画全（3σ + 偏移 + 余量）。脏区必须用上它。
    float ShadowPad(uint32_t spec) const;
    Rect TextBounds(uint32_t handle) const;
    // 文本句柄的"代"。文本缓存到上限会整体清空、句柄号从头再发一遍，
    // 缓存过句柄的控件必须比对这个数，变了就把自己的句柄全丢掉重建。
    uint32_t TextEpoch() const { return textEpoch_; }
    // 文本布局里第 index 个字符左侧的 x（相对布局原点，DIP）。index 落在末尾时给最后一个字符的右侧。
    // 输入框的 caret、选区、鼠标定位都靠这两个，不用自己猜字宽。
    float TextCaretX(uint32_t handle, int index) const;
    // x 落在第几个字符之间（0..字符数）。
    int TextIndexAt(uint32_t handle, float x) const;

    // ---- 帧 ----
    // 把命令流画进场景位图的 dirty 区域（DIP）。
    void Draw(const DrawList& list, const Rect& dirty);
    // 把脏区拷到后备缓冲并提交。
    void Present();
    // 整屏失效（尺寸变化、主题切换）
    void InvalidateAll();

    // 离屏截图
    bool SavePng(const wchar_t* path);
    // 把场景位图读回 BGRA（预乘 alpha），供自检逐像素比对。
    bool ReadPixels(std::vector<uint8_t>* bgra, int* outW, int* outH);
    // 把已经上屏的某块后备缓冲读回 BGRA，用来自检"呈现出去的内容"对不对。
    bool ReadBackBuffer(uint32_t index, std::vector<uint8_t>* bgra);
    UINT BackBufferCount() const { return backCount_; }
    // 诊断开关：每次 Present 前回读即将上屏的缓冲，和场景位图比对并写 xgui.log
    void SetVerifyPresent(bool on) { verifyPresent_ = on; }

    struct Stats {
        uint32_t drawCalls = 0;      // 提交的绘制命令数
        uint32_t bakedShadows = 0;   // 本次新烘焙的阴影数
        uint32_t dirtyRects = 0;
        double lastCpuMs = 0.0;
        double backdropMs = 0.0;   // 其中材质底（Mica 全屏位图 + 噪点）那一段
        double cmdsMs = 0.0;       // 其中命令执行那一段
        double preMs = 0.0;        // 其中阴影烘焙 + 材质准备
        double endDrawMs = 0.0;    // 其中 EndDraw（提交 GPU）那一段
        uint32_t cmdsSkipped = 0;  // 被脏区剔除、没提交给 D2D 的命令数
        long lastHr = 0;
        uint64_t frames = 0;
    };
    const Stats& GetStats() const { return stats_; }
    void ResetFrameStats();

private:
    struct ShadowEntry {
        Microsoft::WRL::ComPtr<ID2D1Bitmap1> bmp;
        float padDip = 0.f;      // 位图相对原矩形的外扩量（含偏移）
        float shiftX = 0.f;      // 绘制时相对矩形的位移
        float shiftY = 0.f;
        uint64_t lastUse = 0;
    };

    // 一个材质一套效果实例，互不干扰：不同 tint 的两个浮层要能同时存在。
    struct MaterialEntry {
        MaterialSpec spec;
        Microsoft::WRL::ComPtr<ID2D1Bitmap1> baked;   // 烘焙结果，绘制时整张拉伸铺满
        bool dirty = true;
        // 配方链：src -> blur -> lumBlend -> colorBlend
        Microsoft::WRL::ComPtr<ID2D1Effect> srcFx;    // BitmapSource：壁纸或快照
        Microsoft::WRL::ComPtr<ID2D1Effect> blurFx;
        Microsoft::WRL::ComPtr<ID2D1Effect> floodTint;
        Microsoft::WRL::ComPtr<ID2D1Effect> tintFade;  // 按 tintOpacity 向 tint 色淡入，末端取图
        Microsoft::WRL::ComPtr<ID2D1Effect> satFx;    // Mica 非激活态：饱和度拉到 0
        Microsoft::WRL::ComPtr<ID2D1Effect> lumFx;    // 亮度归一：把壁纸整体提亮/压暗到主题色的量级
    };

    bool CreateDevices();
    bool CreateScene();
    void ExecuteCmds(const DrawList& list, const Rect& clip);
    void PrebakeShadows(const DrawList& list, const Rect& clip);
    // 材质：建效果链 / 烘焙 / 帧首调度 / 铺底
    bool BuildMaterialEffects(MaterialEntry& e);
    bool BakeMaterial(uint32_t id);
    bool BakeMicaLike(MaterialEntry& e);        // src/Materials/Mica/Mica.cpp
    bool BakeAcrylic(MaterialEntry& e);         // src/Materials/Acrylic/Acrylic.cpp
    void PrepareFrameMaterials(const DrawList& list);
    void DrawBackdrop(const Rect& clip);
    // 把 scene 的某块 DIP 区域拷进快照，返回可直接喂给效果的位图
    ID2D1Bitmap* SnapshotScene(const Rect& dipRect);
    // Acrylic 烘焙图的取样原点：本帧所有面板的并集
    const Rect& MaterialUnion() const { return matUnion_; }
    ID2D1BitmapBrush* NoiseBrush();
    ID2D1Geometry* RoundClipGeometry(const Rect& r, float radius);
    // 圆弧几何：以 (0,0) 为圆心，绘制时靠平移落位。半径/角度量化后缓存，
    // Spinner 每帧只转角度，量化到 2° 就能一直命中。
    ID2D1Geometry* ArcGeometry(float radius, float fromDeg, float sweepDeg);
    ID2D1StrokeStyle* RoundStroke();
    bool CreateSwapchain();
    bool RecreateSize(int pixelW, int pixelH, float dpi);
    ID2D1SolidColorBrush* Brush(const Color& c);
    IDWriteTextFormat* Format(const TextSpec& spec);
    const ShadowEntry* GetShadow(uint32_t spec, float radius, float w, float h);
    const ShadowEntry* BakeShadow(uint32_t specId, const ShadowSpec& spec, float radius,
                                  float w, float h);
    void DrawBackbuffer(uint32_t index, const Rect& dipRect);
    UINT CurrentBufferIndex();
    void PresentInternal();

    HWND hwnd_ = nullptr;
    bool comp_ = false;
    bool offscreen_ = false;
    int pxW_ = 0, pxH_ = 0;
    float dpi_ = 96.f;

    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3dCtx_;
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2dDevice_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> dc_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> compDevice_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> compVisual_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> scene_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> sceneTex_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_[2];
    Microsoft::WRL::ComPtr<ID2D1Effect> shadowFx_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> bakeSrc_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> bakeDst_;
    UINT backCount_ = 2;

    // ---- 材质 ----
    std::vector<MaterialEntry> materials_;
    std::unordered_map<uint32_t, uint32_t> materialKeys_;   // MaterialKeyHash -> id
    uint32_t backdrop_ = 0xFFFFFFFFu;
    bool backdropActive_ = true;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> snapBmp_;          // 本帧画面快照（CopyFromBitmap 从 scene_ 拷）
    Rect matUnion_;                                         // 本帧 Acrylic 快照覆盖的 DIP 矩形（面板并集外扩模糊半径）
    int snapW_ = 0, snapH_ = 0;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> noiseBmp_;          // 128×128 噪声，平铺用
    Microsoft::WRL::ComPtr<ID2D1BitmapBrush> noiseBrush_;
    bool materialsReady_ = false;

    std::unordered_map<uint32_t, Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>> brushes_;
    std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<IDWriteTextFormat>> formats_;
    // 私有字体集合：图标字体不依赖系统装没装
    // 挂进来的私有字体。族名到集合的映射，Format() 按族名命中。
    struct PrivateFont {
        std::wstring family;
        Microsoft::WRL::ComPtr<IDWriteFontCollection> coll;
    };
    std::vector<PrivateFont> privateFonts_;
    std::unordered_map<std::wstring, std::wstring> fontFileFamilies_;   // 源路径 → 族名
    Microsoft::WRL::ComPtr<IDWriteFontCollection> systemColl_;   // 懒加载，查基线用
    std::wstring privateFamily_;   // 最近一次加载的族名（兼容旧调用点）
    std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<IDWriteTextLayout>> layouts_;
    std::vector<std::wstring> textKeys_;
    std::unordered_map<std::wstring, uint32_t> textIds_;
    uint32_t textEpoch_ = 0;
    std::unordered_map<std::wstring, uint32_t> shadowIds_;
    std::vector<ShadowSpec> shadowSpecs_;
    std::unordered_map<uint64_t, ShadowEntry> shadows_;
    std::unordered_map<uint64_t, Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry>> clipGeoms_;
    std::unordered_map<uint64_t, Microsoft::WRL::ComPtr<ID2D1PathGeometry>> arcGeoms_;
    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> roundStroke_;
    std::unordered_map<std::wstring, uint32_t> imageIds_;
    std::vector<Microsoft::WRL::ComPtr<ID2D1Bitmap>> images_;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic_;
    std::vector<uint32_t> clipKinds_;
    std::vector<D2D1_MATRIX_3X2_F> xforms_;   // 变换栈，供浮层进场缩放入场用
    uint64_t clock_ = 0;

    // 只作统计与诊断用：自上次 Present 以来的脏区记录
    std::vector<Rect> pending_;
    void VerifyBackBuffer(UINT index);
    bool fullDirty_ = true;
    bool verifyPresent_ = false;   // 诊断：出图前逐像素校验即将上屏的那块缓冲

    Stats stats_;
};

} // namespace xgui
