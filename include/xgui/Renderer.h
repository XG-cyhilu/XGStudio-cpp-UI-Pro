// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 渲染器：Direct3D 11 + DXGI 合成交换链 + DirectComposition。
// 一块跨帧保留的场景纹理，只重绘脏区，再把整帧拷进后备缓冲。
//
// 这一层管句柄与缓存：文本布局、字体、阴影规格、材质、位图。
// 真正的绘制在 src/d3d/RenderCore，按实例批处理，一条命令一个 quad。

#pragma once

#include "xgui/Export.h"
#include "xgui/Types.h"
#include "xgui/DrawList.h"
#include "xgui/Materials/Material.h"
#include "xgui/ShadowTypes.h"

#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct IDXGISwapChain1;

namespace xgui {

struct RenderCore;
struct Inst;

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
    // 离屏模式：不建交换链，场景纹理即画布，供自检与截图。
    bool InitOffscreen(int pixelW, int pixelH, float dpi = 96.f);

    void Resize(int pixelW, int pixelH, float dpi);
    bool Ready() const;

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
    // 阴影规格：只登记参数，真正的形状由渲染时按矩形现场求距离场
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
    // 把命令流画进场景纹理的 dirty 区域（DIP）。
    void Draw(const DrawList& list, const Rect& dirty);
    // 把脏区拷到后备缓冲并提交。
    void Present();
    // 整屏失效（尺寸变化、主题切换）
    void InvalidateAll();

    // 离屏截图
    bool SavePng(const wchar_t* path);
    // 把场景纹理读回 BGRA（预乘 alpha），供自检逐像素比对。
    bool ReadPixels(std::vector<uint8_t>* bgra, int* outW, int* outH);
    // 把已经上屏的某块后备缓冲读回 BGRA，用来自检"呈现出去的内容"对不对。
    bool ReadBackBuffer(uint32_t index, std::vector<uint8_t>* bgra);
    UINT BackBufferCount() const;
    // 诊断开关：每次 Present 前回读即将上屏的缓冲，和场景纹理比对并写 xgui.log
    void SetVerifyPresent(bool on) { verifyPresent_ = on; }

    struct Stats {
        uint32_t drawCalls = 0;      // 提交的绘制命令数
        uint32_t bakedShadows = 0;   // 保留字段（阴影不再烘位图，恒为 0）
        uint32_t dirtyRects = 0;
        double lastCpuMs = 0.0;
        double backdropMs = 0.0;   // 其中材质底那一段
        double cmdsMs = 0.0;       // 其中命令翻译那一段
        double preMs = 0.0;        // 其中材质准备那一段
        double endDrawMs = 0.0;    // 其中提交 GPU 那一段
        uint32_t cmdsSkipped = 0;  // 被脏区剔除、没进批次的命令数
        long lastHr = 0;
        uint64_t frames = 0;
    };
    const Stats& GetStats() const { return stats_; }
    void ResetFrameStats();

private:
    // 文本句柄 → 布局
    IDWriteTextLayout* LayoutOf(uint32_t handle) const;
    IDWriteTextFormat* Format(const TextSpec& spec);
    bool CreateDevices();
    bool RecreateSize(int pixelW, int pixelH, float dpi);
    // 把命令流翻译成实例
    void ExecuteCmds(const DrawList& list, const Rect& clip);
    // 材质：Mica 全屏底 + Acrylic 面板底
    void PrepareFrameMaterials(const DrawList& list);
    bool BakeMicaLike(const MaterialSpec& spec);
    bool BakeAcrylic(const MaterialSpec& spec, const Rect& area);
    void DrawBackdrop(const Rect& clip);
    void VerifyBackBuffer(UINT index);
    // 位图句柄 → 图集里的一块
    bool ResolveImage(uint32_t handle, Rect* atlasPx, float* w, float* h) const;

    HWND hwnd_ = nullptr;
    bool comp_ = false;
    bool offscreen_ = false;
    int pxW_ = 0, pxH_ = 0;
    float dpi_ = 96.f;

    std::unique_ptr<RenderCore> core_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic_;

    // 私有字体集合：图标字体不依赖系统装没装
    struct PrivateFont {
        std::wstring family;
        Microsoft::WRL::ComPtr<IDWriteFontCollection> coll;
    };
    std::vector<PrivateFont> privateFonts_;
    std::unordered_map<std::wstring, std::wstring> fontFileFamilies_;   // 源路径 → 族名
    Microsoft::WRL::ComPtr<IDWriteFontCollection> systemColl_;   // 懒加载，查基线用
    std::wstring privateFamily_;   // 最近一次加载的族名（兼容旧调用点）

    std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<IDWriteTextFormat>> formats_;
    std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<IDWriteTextLayout>> layouts_;
    std::vector<std::wstring> textKeys_;
    std::unordered_map<std::wstring, uint32_t> textIds_;
    uint32_t textEpoch_ = 0;

    std::vector<ShadowSpec> shadowSpecs_;
    std::unordered_map<std::wstring, uint32_t> shadowIds_;

    struct MaterialSlot {
        MaterialSpec spec;
        bool dirty = true;
        // 烘焙结果在这张材质纹理里的位置（DIP 原点 + 尺寸）。Mica 用整张，Acrylic 用子区域。
        Rect region;
        bool baked = false;
    };
    std::vector<MaterialSlot> materials_;
    std::unordered_map<uint32_t, uint32_t> materialKeys_;
    uint32_t backdrop_ = 0xFFFFFFFFu;
    bool backdropActive_ = true;
    bool micaBaked_ = false;
    Rect acrylicRegion_;    // 本帧 Acrylic 快照的 DIP 区域

    std::unordered_map<std::wstring, uint32_t> imageIds_;
    struct ImageSlot {
        Rect atlasPx;      // 图集里的像素矩形
        float w = 0.f, h = 0.f;   // 原始尺寸（DIP）
        bool valid = false;
    };
    std::vector<ImageSlot> images_;

    uint64_t clock_ = 0;
    std::vector<Rect> pending_;
    bool fullDirty_ = true;
    bool verifyPresent_ = false;

    Stats stats_;
};

} // namespace xgui
