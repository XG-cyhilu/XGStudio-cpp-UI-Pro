// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <wincodec.h>

#include <algorithm>
#include <chrono>
#include <cstring>

#pragma comment(lib, "dcomp.lib")
#pragma comment(lib, "windowscodecs.lib")

using Microsoft::WRL::ComPtr;

namespace xgui {

namespace {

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
            if (FAILED(hr)) return false;
        }
    }

    d3d_.As(&dxgiDevice_);
    if (!dxgiDevice_) return false;
    {
        Microsoft::WRL::ComPtr<IDXGIDevice1> d1;
        if (SUCCEEDED(dxgiDevice_.As(&d1)) && d1) d1->SetMaximumFrameLatency(1);
    }

    D2D1_FACTORY_OPTIONS opt = {};
#ifdef _DEBUG
    opt.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
#endif
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
                                 &opt, (void**)d2dFactory_.GetAddressOf())))
        return false;

    if (FAILED(d2dFactory_->CreateDevice(dxgiDevice_.Get(), &d2dDevice_))) return false;
    if (FAILED(d2dDevice_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc_))) return false;

    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   (IUnknown**)dwrite_.GetAddressOf())))
        return false;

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

    UINT w = 0, h = 0;
    RECT rc;
    GetClientRect(hwnd, &rc);
    w = (UINT)(rc.right - rc.left);
    h = (UINT)(rc.bottom - rc.top);
    float dpi = 96.f;
    if (hwnd) dpi = (float)GetDpiForWindow(hwnd);
    if (dpi <= 0.f) dpi = 96.f;

    if (!CreateSwapchain()) return false;
    if (!RecreateSize((int)w, (int)h, dpi)) return false;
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
    if (FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), (void**)factory.GetAddressOf())))
        return false;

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

    HRESULT hr;
    if (comp_) {
        hr = factory->CreateSwapChainForComposition(d3d_.Get(), &desc, nullptr, &swap_);
        if (FAILED(hr)) return false;
        if (FAILED(DCompositionCreateDevice(dxgiDevice_.Get(), __uuidof(IDCompositionDevice),
                                            (void**)compDevice_.GetAddressOf())))
            return false;
        if (FAILED(compDevice_->CreateTargetForHwnd(hwnd_, TRUE, &compTarget_))) return false;
        if (FAILED(compDevice_->CreateVisual(&compVisual_))) return false;
        compVisual_->SetContent(swap_.Get());
        compTarget_->SetRoot(compVisual_.Get());
        compDevice_->Commit();
    } else {
        hr = factory->CreateSwapChainForHwnd(d3d_.Get(), hwnd_, &desc, nullptr, nullptr, &swap_);
        if (FAILED(hr)) return false;
    }
    return true;
}

bool Renderer::CreateScene() {
    if (pxW_ <= 0 || pxH_ <= 0) return false;
    scene_.Reset();
    back_[0].Reset();
    back_[1].Reset();

    if (swap_) {
        if (FAILED(swap_->ResizeBuffers(backCount_, (UINT)pxW_, (UINT)pxH_,
                                        DXGI_FORMAT_B8G8R8A8_UNORM, 0)))
            return false;
        for (UINT i = 0; i < backCount_; ++i) {
            ComPtr<IDXGISurface> surface;
            if (FAILED(swap_->GetBuffer(i, IID_PPV_ARGS(&surface)))) return false;
            D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_TARGET, kPixelFormatBGRA, dpi_, dpi_);
            if (FAILED(dc_->CreateBitmapFromDxgiSurface(surface.Get(), &props, &back_[i])))
                return false;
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

    for (auto& list : pending_) list.clear();
    for (auto& list : pending_) list.push_back(ClientRect());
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
    for (auto& list : pending_) {
        list.clear();
        list.push_back(ClientRect());
    }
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
    PrebakeShadows(list);

    dc_->SetTarget(scene_.Get());
    dc_->BeginDraw();
    dc_->SetTransform(D2D1::Matrix3x2F::Identity());
    dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    dc_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    dc_->PushAxisAlignedClip(clip.D2D(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    ExecuteCmds(list, clip);

    dc_->PopAxisAlignedClip();
    stats_.lastHr = (long)dc_->EndDraw();
    dc_->SetTarget(nullptr);

    // 脏区登记到每个后备缓冲
    if (fullDirty_) {
        for (auto& l : pending_) { l.clear(); l.push_back(ClientRect()); }
        fullDirty_ = false;
    } else {
        for (auto& l : pending_) l.push_back(clip);
    }

    auto t1 = std::chrono::steady_clock::now();
    stats_.lastCpuMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    stats_.frames++;
}

void Renderer::DrawBackbuffer(const Rect& dipRect) {
    if (dipRect.Empty()) return;
    UINT idx = CurrentBufferIndex();
    if (idx >= backCount_ || !back_[idx]) idx = 0;

    dc_->SetTarget(back_[idx].Get());
    dc_->BeginDraw();
    dc_->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
    dc_->DrawBitmap(scene_.Get(), dipRect.D2D(), 1.f, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR,
                    dipRect.D2D());
    dc_->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    dc_->EndDraw();
    dc_->SetTarget(nullptr);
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

    UINT idx = CurrentBufferIndex();
    if (idx >= backCount_) idx = 0;

    std::vector<Rect>& pend = pending_[idx];
    stats_.dirtyRects = (uint32_t)pend.size();
    if (pend.empty()) return;

    // 逐块拷贝：成本与脏区面积成正比，两块对角脏区也不会退化成全屏
    for (const Rect& r : pend) DrawBackbuffer(r);
    pend.clear();

    swap_->Present(1, 0);
    if (comp_ && compDevice_) compDevice_->Commit();
}

void Renderer::ResetFrameStats() {
    stats_.drawCalls = 0;
    stats_.bakedShadows = 0;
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
