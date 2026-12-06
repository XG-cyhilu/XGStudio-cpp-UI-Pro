// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <chrono>
#include <cstring>

#pragma comment(lib, "dcomp.lib")
#pragma comment(lib, "windowscodecs.lib")

using Microsoft::WRL::ComPtr;

namespace xgui {

namespace {

// 初始化阶段的失败原因必须能查：直接落盘，不进 GUI
void XLog(const wchar_t* fmt, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    vswprintf_s(buf, fmt, ap);
    va_end(ap);
    FILE* f = _wfopen(L"xgui.log", L"a, ccs=UTF-8");
    if (f) { fwprintf(f, L"%s\n", buf); fclose(f); }
}

const D2D1_PIXEL_FORMAT kPixelFormatBGRA =
    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);

Rect UnionRects(const Rect& a, const Rect& b) { return a.Empty() ? b : (b.Empty() ? a : a.Union(b)); }

} // namespace

Renderer::Renderer() = default;
Renderer::~Renderer() = default;

bool Renderer::CreateDevices() {
    D3D11_CREATE_DEVICE_FLAG flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
                                   D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                   levels, _countof(levels), D3D11_SDK_VERSION,
                                   &d3d_, nullptr, &d3dCtx_);
    if (FAILED(hr)) {
#ifdef _DEBUG
        // 调试层不一定装了，退一步重试
        flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                               levels, _countof(levels), D3D11_SDK_VERSION,
                               &d3d_, nullptr, &d3dCtx_);
#endif
        if (FAILED(hr)) {
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                                   D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, _countof(levels),
                                   D3D11_SDK_VERSION, &d3d_, nullptr, &d3dCtx_);
            if (FAILED(hr)) {
                XLog(L"d3d11 create failed (hw+warp) hr=0x%08lX", (unsigned long)hr);
                return false;
            }
            XLog(L"d3d11 fell back to WARP");
        }
    }

    d3d_.As(&dxgiDevice_);
    if (!dxgiDevice_) { XLog(L"qi IDXGIDevice failed"); return false; }
    {
        Microsoft::WRL::ComPtr<IDXGIDevice1> d1;
        if (SUCCEEDED(dxgiDevice_.As(&d1)) && d1) d1->SetMaximumFrameLatency(1);
    }

    D2D1_FACTORY_OPTIONS opt = {};
#ifdef _DEBUG
    opt.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
#endif
    HRESULT hrFactory = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                          __uuidof(ID2D1Factory1), &opt,
                                          (void**)d2dFactory_.GetAddressOf());
    if (FAILED(hrFactory)) {
        XLog(L"d2d1 factory hr=0x%08lX", (unsigned long)hrFactory);
        return false;
    }

    HRESULT hrDev = d2dFactory_->CreateDevice(dxgiDevice_.Get(), &d2dDevice_);
    if (FAILED(hrDev)) { XLog(L"d2d create device hr=0x%08lX", (unsigned long)hrDev); return false; }

    HRESULT hrCtx = d2dDevice_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc_);
    if (FAILED(hrCtx)) { XLog(L"d2d create context hr=0x%08lX", (unsigned long)hrCtx); return false; }

    HRESULT hrDw = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       (IUnknown**)dwrite_.GetAddressOf());
    if (FAILED(hrDw)) { XLog(L"dwrite hr=0x%08lX", (unsigned long)hrDw); return false; }

    // 阴影效果实例常驻，绝不进帧循环
    if (SUCCEEDED(dc_->CreateEffect(CLSID_D2D1Shadow, &shadowFx_)) && shadowFx_) {
        shadowFx_->SetValue(D2D1_SHADOW_PROP_OPTIMIZATION, D2D1_SHADOW_OPTIMIZATION_SPEED);
    }
    return true;
}

bool Renderer::InitWindow(HWND hwnd, bool useComp) {
    hwnd_ = hwnd;
    comp_ = useComp;
    offscreen_ = false;
    if (!CreateDevices()) return false;

    RECT rc;
    GetClientRect(hwnd, &rc);
    int cw = (int)(rc.right - rc.left);
    int chh = (int)(rc.bottom - rc.top);
    float dpi = 96.f;
    if (hwnd) dpi = (float)GetDpiForWindow(hwnd);
    if (dpi <= 0.f) dpi = 96.f;

    // 先把尺寸/DPI 落定，交换链一次建到正确尺寸，避免 1x1 再 ResizeBuffers
    pxW_ = cw > 0 ? cw : 1;
    pxH_ = chh > 0 ? chh : 1;
    dpi_ = dpi;

    if (!CreateSwapchain()) {
        XLog(L"CreateSwapchain failed (comp=%d, %dx%d)", comp_ ? 1 : 0, pxW_, pxH_);
        return false;
    }
    if (!CreateScene()) {
        XLog(L"CreateScene failed (%dx%d dpi=%.0f)", pxW_, pxH_, dpi_);
        return false;
    }
    fullDirty_ = true;
    return true;
}

bool Renderer::InitOffscreen(int pixelW, int pixelH, float dpi) {
    offscreen_ = true;
    comp_ = false;
    if (!CreateDevices()) return false;
    return RecreateSize(pixelW, pixelH, dpi);
}

bool Renderer::CreateSwapchain() {
    ComPtr<IDXGIFactory2> factory;
    ComPtr<IDXGIAdapter> adapter;
    dxgiDevice_->GetAdapter(&adapter);
    HRESULT hr = adapter ? adapter->GetParent(__uuidof(IDXGIFactory2),
                                              (void**)factory.GetAddressOf())
                         : E_FAIL;
    if (FAILED(hr) || !factory) {
        XLog(L"dxgi factory hr=0x%08lX", (unsigned long)hr);
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 desc = {};
    desc.Width = (UINT)pxW_ > 0 ? (UINT)pxW_ : 1;
    desc.Height = (UINT)pxH_ > 0 ? (UINT)pxH_ : 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = backCount_;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = comp_ ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE;

    HRESULT hr2;
    if (comp_) {
        hr2 = factory->CreateSwapChainForComposition(d3d_.Get(), &desc, nullptr, &swap_);
        if (FAILED(hr2)) { XLog(L"CreateSwapChainForComposition hr=0x%08lX", (unsigned long)hr2); return false; }
        hr2 = DCompositionCreateDevice(dxgiDevice_.Get(), __uuidof(IDCompositionDevice),
                                      (void**)compDevice_.GetAddressOf());
        if (FAILED(hr2)) { XLog(L"DCompositionCreateDevice hr=0x%08lX", (unsigned long)hr2); return false; }
        hr2 = compDevice_->CreateTargetForHwnd(hwnd_, TRUE, &compTarget_);
        if (FAILED(hr2)) { XLog(L"CreateTargetForHwnd hr=0x%08lX", (unsigned long)hr2); return false; }
        hr2 = compDevice_->CreateVisual(&compVisual_);
        if (FAILED(hr2)) { XLog(L"CreateVisual hr=0x%08lX", (unsigned long)hr2); return false; }
        compVisual_->SetContent(swap_.Get());
        compTarget_->SetRoot(compVisual_.Get());
        compDevice_->Commit();
    } else {
        hr2 = factory->CreateSwapChainForHwnd(d3d_.Get(), hwnd_, &desc, nullptr, nullptr, &swap_);
        if (FAILED(hr2)) { XLog(L"CreateSwapChainForHwnd hr=0x%08lX", (unsigned long)hr2); return false; }
    }
    return true;
}

bool Renderer::CreateScene() {
    if (pxW_ <= 0 || pxH_ <= 0) return false;
    scene_.Reset();
    back_[0].Reset();
    back_[1].Reset();

    if (swap_) {
        DXGI_SWAP_CHAIN_DESC1 cur = {};
        swap_->GetDesc1(&cur);
        if ((int)cur.Width != pxW_ || (int)cur.Height != pxH_) {
            HRESULT hr = swap_->ResizeBuffers(backCount_, (UINT)pxW_, (UINT)pxH_,
                                              DXGI_FORMAT_B8G8R8A8_UNORM, 0);
            if (FAILED(hr)) { XLog(L"ResizeBuffers %dx%d hr=0x%08lX", pxW_, pxH_, (unsigned long)hr); return false; }
        }

        for (UINT i = 0; i < backCount_; ++i) {
            HRESULT hr = swap_->GetBuffer(i, IID_PPV_ARGS(&back_[i]));
            if (FAILED(hr)) { XLog(L"GetBuffer %u hr=0x%08lX", i, (unsigned long)hr); return false; }
        }
    }

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET, kPixelFormatBGRA, dpi_, dpi_);

    // 场景位图背后放一块自己的 D3D 纹理，截图时能走 staging 回读
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)pxW_;
    td.Height = (UINT)pxH_;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    sceneTex_.Reset();
    if (FAILED(d3d_->CreateTexture2D(&td, nullptr, &sceneTex_))) return false;

    ComPtr<IDXGISurface> sceneSurface;
    sceneTex_.As(&sceneSurface);
    if (!sceneSurface) return false;
    if (FAILED(dc_->CreateBitmapFromDxgiSurface(sceneSurface.Get(), &props, &scene_)))
        return false;

    dc_->SetDpi(dpi_, dpi_);
    // 场景位图起点必须是全透明，之后只按脏区覆盖
    dc_->SetTarget(scene_.Get());
    dc_->BeginDraw();
    dc_->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
    dc_->EndDraw();
    dc_->SetTarget(nullptr);

    pending_.clear();
    pending_.push_back(ClientRect());
    return true;
}

bool Renderer::RecreateSize(int pixelW, int pixelH, float dpi) {
    if (pixelW < 1) pixelW = 1;
    if (pixelH < 1) pixelH = 1;
    pxW_ = pixelW;
    pxH_ = pixelH;
    dpi_ = dpi > 0.f ? dpi : 96.f;
    if (!CreateScene()) return false;
    fullDirty_ = true;
    shadows_.clear();
    return true;
}

void Renderer::Resize(int pixelW, int pixelH, float dpi) {
    if (pixelW == pxW_ && pixelH == pxH_ && dpi == dpi_) return;
    RecreateSize(pixelW, pixelH, dpi);
}

void Renderer::InvalidateAll() {
    fullDirty_ = true;
    pending_.clear();
    pending_.push_back(ClientRect());
    // 布局尺寸变化后所有阴影都要重烘
    shadows_.clear();
}

ID2D1SolidColorBrush* Renderer::Brush(const Color& c) {
    uint32_t key = c.Key();
    auto it = brushes_.find(key);
    if (it != brushes_.end()) return it->second.Get();
    ComPtr<ID2D1SolidColorBrush> brush;
    if (FAILED(dc_->CreateSolidColorBrush(c.D2D(), &brush))) return nullptr;
    auto& slot = brushes_[key];
    slot = brush;
    return slot.Get();
}

void Renderer::Draw(const DrawList& list, const Rect& dirty) {
    if (!scene_ || dirty.Empty()) return;
    auto t0 = std::chrono::steady_clock::now();

    const Rect clip = dirty.Intersect(ClientRect());
    if (clip.Empty()) return;

    // 阴影烘焙要切渲染目标，必须在 BeginDraw 之前完成
    auto tp0 = std::chrono::steady_clock::now();
    PrebakeShadows(list, clip);
    // 材质同理：Mica 只在脏了才烘，Acrylic 每帧重烘一次（内容变了）。
    // 顺序也重要——Acrylic 的快照必须是"本帧之前"的画面。
    PrepareFrameMaterials(list);
    auto tp1 = std::chrono::steady_clock::now();
    stats_.preMs = std::chrono::duration<double, std::milli>(tp1 - tp0).count();

    dc_->SetTarget(scene_.Get());
    dc_->BeginDraw();
    dc_->SetTransform(D2D1::Matrix3x2F::Identity());
    dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    dc_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    dc_->PushAxisAlignedClip(clip.D2D(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // 窗口底：Mica 铺在脏区下面，Acrylic 才糊得到它
    auto tb0 = std::chrono::steady_clock::now();
    DrawBackdrop(clip);
    auto tb1 = std::chrono::steady_clock::now();
    stats_.backdropMs = std::chrono::duration<double, std::milli>(tb1 - tb0).count();

    auto tc0 = std::chrono::steady_clock::now();
    ExecuteCmds(list, clip);
    auto tc1 = std::chrono::steady_clock::now();
    stats_.cmdsMs = std::chrono::duration<double, std::milli>(tc1 - tc0).count();

    dc_->PopAxisAlignedClip();
    auto te0 = std::chrono::steady_clock::now();
    stats_.lastHr = (long)dc_->EndDraw();
    dc_->SetTarget(nullptr);
    auto te1 = std::chrono::steady_clock::now();
    stats_.endDrawMs = std::chrono::duration<double, std::milli>(te1 - te0).count();

    // 脏区只作记录（绘制本身已经限量）；上屏是整帧拷贝
    if (fullDirty_) {
        fullDirty_ = false;
        pending_.clear();
        pending_.push_back(ClientRect());
    } else {
        pending_.push_back(clip);
    }

    auto t1 = std::chrono::steady_clock::now();
    stats_.lastCpuMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    stats_.frames++;
}

void Renderer::DrawBackbuffer(uint32_t index, const Rect& dipRect) {
    // 脏区从场景纹理直接拷到后备缓冲：不进 D2D，per-pixel alpha 原样保留
    if (dipRect.Empty() || !sceneTex_ || !swap_) return;
    if (index >= backCount_ || !back_[index]) return;

    float scale = Scale();
    int l = (int)std::floor(dipRect.x * scale);
    int t = (int)std::floor(dipRect.y * scale);
    int r = (int)std::ceil(dipRect.R() * scale);
    int b = (int)std::ceil(dipRect.B() * scale);
    l = (std::max)(0, l); t = (std::max)(0, t);
    r = (std::min)(pxW_, r); b = (std::min)(pxH_, b);
    if (r <= l || b <= t) return;

    D3D11_BOX box = {};
    box.left = (UINT)l; box.top = (UINT)t; box.front = 0;
    box.right = (UINT)r; box.bottom = (UINT)b; box.back = 1;
    d3dCtx_->CopySubresourceRegion(back_[index].Get(), 0, (UINT)l, (UINT)t, 0,
                                   sceneTex_.Get(), 0, &box);
}

void Renderer::Present() {
    PresentInternal();
}

UINT Renderer::CurrentBufferIndex() {
    if (!swap_) return 0;
    Microsoft::WRL::ComPtr<IDXGISwapChain3> sc3;
    if (SUCCEEDED(swap_.As(&sc3)) && sc3) return sc3->GetCurrentBackBufferIndex();
    return 0;
}

void Renderer::PresentInternal() {
    if (offscreen_ || !swap_) return;
    if (pending_.empty()) return;

    stats_.dirtyRects = (uint32_t)pending_.size();
    pending_.clear();

    // 合成交换链的后备缓冲不能可靠地做局部更新：实测 GetCurrentBackBufferIndex
    // 在某些环境下恒定返回 0，且对"正在显示的那块"写入会被丢弃或延迟生效，
    // 屏幕上就会出现"旧帧 + 局部新像素"的拼贴（抖动/闪烁）。
    // 所以呈现统一走整帧拷贝——绘制本身仍然只画脏区，代价只有一次显存内 blit。
    for (UINT i = 0; i < backCount_; ++i) DrawBackbuffer(i, ClientRect());

    if (verifyPresent_) {
        for (UINT i = 0; i < backCount_; ++i) VerifyBackBuffer(i);
    }

    HRESULT hr = swap_->Present(1, 0);
    stats_.lastHr = (long)hr;
    if (FAILED(hr)) XLog(L"Present hr=0x%08lX", (unsigned long)hr);
    if (comp_ && compDevice_) compDevice_->Commit();
}

// 诊断：即将上屏的缓冲必须和场景位图逐像素一致，否则屏幕上就是拼贴的旧内容
void Renderer::VerifyBackBuffer(UINT index) {
    std::vector<uint8_t> scene, back;
    int sw = 0, sh = 0;
    if (!ReadPixels(&scene, &sw, &sh)) return;
    if (!ReadBackBuffer(index, &back) || (int)back.size() != sw * sh * 4) return;

    long long n = 0;
    int l = 1 << 30, t = 1 << 30, r = -1, b = -1;
    for (int y = 0; y < sh; ++y) {
        for (int x = 0; x < sw; ++x) {
            size_t o = ((size_t)y * sw + (size_t)x) * 4;
            if (scene[o] != back[o] || scene[o + 1] != back[o + 1] ||
                scene[o + 2] != back[o + 2]) {
                ++n;
                if (x < l) l = x;
                if (x > r) r = x;
                if (y < t) t = y;
                if (y > b) b = y;
            }
        }
    }
    if (n) XLog(L"present-verify buffer=%u px=%lld bbox=%d,%d-%d,%d", index, n, l, t, r, b);
    else   XLog(L"present-verify buffer=%u ok", index);
}

void Renderer::ResetFrameStats() {
    stats_.drawCalls = 0;
    stats_.cmdsSkipped = 0;
    stats_.bakedShadows = 0;
}

bool Renderer::ReadPixels(std::vector<uint8_t>* bgra, int* outW, int* outH) {
    if (!scene_ || !sceneTex_ || !bgra) return false;

    D3D11_TEXTURE2D_DESC sd = {};
    sceneTex_->GetDesc(&sd);

    D3D11_TEXTURE2D_DESC stageDesc = sd;
    stageDesc.Usage = D3D11_USAGE_STAGING;
    stageDesc.BindFlags = 0;
    stageDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stageDesc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> stage;
    if (FAILED(d3d_->CreateTexture2D(&stageDesc, nullptr, &stage))) return false;
    d3dCtx_->CopyResource(stage.Get(), sceneTex_.Get());
    d3dCtx_->Flush();

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(d3dCtx_->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;

    const int w = (int)sd.Width;
    const int h = (int)sd.Height;
    bgra->resize((size_t)w * (size_t)h * 4);
    for (int y = 0; y < h; ++y) {
        std::memcpy(bgra->data() + (size_t)y * (size_t)w * 4,
                    (const uint8_t*)mapped.pData + (size_t)y * mapped.RowPitch, (size_t)w * 4);
    }
    d3dCtx_->Unmap(stage.Get(), 0);

    if (outW) *outW = w;
    if (outH) *outH = h;
    return true;
}
bool Renderer::ReadBackBuffer(uint32_t index, std::vector<uint8_t>* bgra) {
    if (!bgra || index >= backCount_ || !back_[index]) return false;

    D3D11_TEXTURE2D_DESC sd = {};
    back_[index]->GetDesc(&sd);

    D3D11_TEXTURE2D_DESC stageDesc = sd;
    stageDesc.Usage = D3D11_USAGE_STAGING;
    stageDesc.BindFlags = 0;
    stageDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stageDesc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> stage;
    if (FAILED(d3d_->CreateTexture2D(&stageDesc, nullptr, &stage))) return false;
    d3dCtx_->CopyResource(stage.Get(), back_[index].Get());
    d3dCtx_->Flush();

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(d3dCtx_->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;

    const int w = (int)sd.Width;
    const int h = (int)sd.Height;
    bgra->resize((size_t)w * (size_t)h * 4);
    for (int y = 0; y < h; ++y) {
        std::memcpy(bgra->data() + (size_t)y * (size_t)w * 4,
                    (const uint8_t*)mapped.pData + (size_t)y * mapped.RowPitch, (size_t)w * 4);
    }
    d3dCtx_->Unmap(stage.Get(), 0);
    return true;
}

bool Renderer::SavePng(const wchar_t* path) {
    if (!scene_) return false;

    // 场景位图背后的 D3D 纹理，走 staging 回读
    ComPtr<ID3D11Texture2D> src = sceneTex_;
    if (!src) return false;

    D3D11_TEXTURE2D_DESC sd = {};
    src->GetDesc(&sd);

    D3D11_TEXTURE2D_DESC stageDesc = sd;
    stageDesc.Usage = D3D11_USAGE_STAGING;
    stageDesc.BindFlags = 0;
    stageDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stageDesc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> stage;
    if (FAILED(d3d_->CreateTexture2D(&stageDesc, nullptr, &stage))) return false;
    d3dCtx_->CopyResource(stage.Get(), src.Get());
    d3dCtx_->Flush();

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(d3dCtx_->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;

    bool ok = false;
    {
        ComPtr<IWICImagingFactory> wic;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                       CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
            ComPtr<IWICStream> stream;
            if (SUCCEEDED(wic->CreateStream(&stream)) &&
                SUCCEEDED(stream->InitializeFromFilename(path, GENERIC_WRITE))) {
                ComPtr<IWICBitmapEncoder> enc;
                if (SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                    SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache))) {
                    ComPtr<IWICBitmapFrameEncode> frame;
                    ComPtr<IPropertyBag2> bag;
                    if (SUCCEEDED(enc->CreateNewFrame(&frame, &bag))) {
                        frame->Initialize(bag.Get());
                        frame->SetSize((UINT)pxW_, (UINT)pxH_);
                        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
                        frame->SetPixelFormat(&fmt);

                        // 场景位图是预乘 alpha；我们的截图都是不透明底，直接按 BGRA 写
                        std::vector<BYTE> row((size_t)pxW_ * 4);
                        for (int y = 0; y < pxH_; ++y) {
                            const BYTE* p = (const BYTE*)mapped.pData + (size_t)y * mapped.RowPitch;
                            memcpy(row.data(), p, row.size());
                            frame->WritePixels(1, (UINT)row.size(), (UINT)row.size(), row.data());
                        }
                        frame->Commit();
                    }
                    enc->Commit();
                }
                stream->Commit(STGC_DEFAULT);
                ok = true;
            }
        }
    }

    d3dCtx_->Unmap(stage.Get(), 0);
    return ok;
}

} // namespace xgui
