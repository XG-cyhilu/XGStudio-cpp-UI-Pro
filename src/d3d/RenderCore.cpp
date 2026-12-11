// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Direct3D 11 渲染核心的实现。整份文件不出现任何 Direct2D 类型。

#include "RenderCore.h"

#include "Shaders.h"

#include <d3dcompiler.h>
#include <dwrite_3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dcomp.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "windowscodecs.lib")

using Microsoft::WRL::ComPtr;

namespace xgui {

namespace {

void RLog(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    FILE* f = nullptr;
    fopen_s(&f, "xgui.log", "a");
    if (f) { fprintf(f, "%s\n", buf); fclose(f); }
}

struct GlobalsCB {
    float viewport[2];
    float scale;
    float pad;
};

struct PostCB {
    float texel[2];
    float dir[2];
    float sigma;
    float mode;
    float pad[2];
};

// 全屏三角形条带的 4 个顶点
const D3D11_PRIMITIVE_TOPOLOGY kQuadTopology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;

// 覆盖率 → 存入图集的灰度。gamma 0.88 只补回 sRGB 下细笔画丢掉的视觉重量，
// 再高就会把已经糊了的笔画重新顶实，抗锯齿又白做了。
struct CoverLut {
    uint8_t v[256];
    CoverLut() {
        for (int i = 0; i < 256; ++i) {
            const float c = (float)i / 255.f;
            const float g = std::pow(c, 0.88f);
            const int q = (int)(g * 255.f + 0.5f);
            v[i] = (uint8_t)(q < 0 ? 0 : (q > 255 ? 255 : q));
        }
    }
};
const CoverLut kCoverLut;

bool Compile(const char* src, const char* entry, const char* target, ID3DBlob** out) {
    ComPtr<ID3DBlob> err;
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
#ifdef _DEBUG
    flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
    HRESULT hr = D3DCompile(src, strlen(src), "xgui", nullptr, nullptr, entry, target, flags, 0,
                            out, &err);
    if (FAILED(hr)) {
        RLog("compile %s failed hr=0x%08lX", entry, (unsigned long)hr);
        if (err) RLog("%.*s", (int)err->GetBufferSize(), (const char*)err->GetBufferPointer());
        return false;
    }
    return true;
}

} // namespace

RenderCore::RenderCore() = default;
RenderCore::~RenderCore() { Shutdown(); }

// ---------------------------------------------------------------- 设备

bool RenderCore::CreateDevice() {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    // 诊断开关：设了 XGUI_D3D_DEBUG 就走调试层，管线不完整之类的错误会进 InfoQueue
    wchar_t env[8] = {};
    if (GetEnvironmentVariableW(L"XGUI_D3D_DEBUG", env, 8)) flags |= D3D11_CREATE_DEVICE_DEBUG;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels,
                                   _countof(levels), D3D11_SDK_VERSION, &device_, nullptr, &ctx_);
    if (FAILED(hr) && (flags & D3D11_CREATE_DEVICE_DEBUG)) {
        // 机器上没装调试层：摘掉重试
        flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels,
                               _countof(levels), D3D11_SDK_VERSION, &device_, nullptr, &ctx_);
    }
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                               D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, _countof(levels),
                               D3D11_SDK_VERSION, &device_, nullptr, &ctx_);
        RLog("d3d11 fell back to WARP hr=0x%08lX", (unsigned long)hr);
    }
    if (FAILED(hr) || !device_ || !ctx_) return false;

    {   // 调试层产生了消息就落到日志，Release 下也能看到
        ComPtr<ID3D11InfoQueue> iq;
        if (SUCCEEDED(device_.As(&iq)) && iq) {
            iq->SetMessageCountLimit(256);
            UINT64 n = iq->GetNumStoredMessages();
            for (UINT64 i = 0; i < n && i < 64; ++i) {
                SIZE_T len = 0;
                if (FAILED(iq->GetMessage(i, nullptr, &len)) || !len) continue;
                std::vector<char> buf(len);
                D3D11_MESSAGE* msg = (D3D11_MESSAGE*)buf.data();
                if (SUCCEEDED(iq->GetMessage(i, msg, &len)))
                    RLog("d3d-msg sev=%d: %.*s", (int)msg->Severity,
                         (int)msg->DescriptionByteLength, msg->pDescription);
            }
            iq->ClearStoredMessages();
        }
    }

    ComPtr<IDXGIDevice1> dxgiDev;
    if (SUCCEEDED(device_.As(&dxgiDev)) && dxgiDev) dxgiDev->SetMaximumFrameLatency(1);

    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   (IUnknown**)dwrite_.GetAddressOf())))
        return false;

    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic_));
    return true;
}

bool RenderCore::CreateSwapchain(HWND hwnd, bool comp) {
    ComPtr<IDXGIDevice> dxgiDev;
    if (FAILED(device_.As(&dxgiDev)) || !dxgiDev) return false;
    ComPtr<IDXGIAdapter> adapter;
    dxgiDev->GetAdapter(&adapter);
    ComPtr<IDXGIFactory2> factory;
    if (!adapter || FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), (void**)&factory)) ||
        !factory)
        return false;

    DXGI_SWAP_CHAIN_DESC1 desc = {};
    desc.Width = (UINT)(pxW_ > 0 ? pxW_ : 1);
    desc.Height = (UINT)(pxH_ > 0 ? pxH_ : 1);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = backCount_;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = comp ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE;

    if (comp) {
        if (FAILED(factory->CreateSwapChainForComposition(device_.Get(), &desc, nullptr, &swap_)))
            return false;
        if (FAILED(DCompositionCreateDevice(dxgiDev.Get(), __uuidof(IDCompositionDevice),
                                            (void**)compDevice_.GetAddressOf())))
            return false;
        if (FAILED(compDevice_->CreateTargetForHwnd(hwnd, TRUE, &compTarget_))) return false;
        if (FAILED(compDevice_->CreateVisual(&compVisual_))) return false;
        compVisual_->SetContent(swap_.Get());
        compTarget_->SetRoot(compVisual_.Get());
        compDevice_->Commit();
    } else {
        if (FAILED(factory->CreateSwapChainForHwnd(device_.Get(), hwnd, &desc, nullptr, nullptr,
                                                   &swap_)))
            return false;
    }
    return true;
}

bool RenderCore::CreateTargets() {
    scene_.Reset();
    sceneRTV_.Reset();
    sceneSRV_.Reset();
    for (UINT i = 0; i < 2; ++i) back_[i].Reset();

    if (swap_) {
        DXGI_SWAP_CHAIN_DESC1 cur = {};
        swap_->GetDesc1(&cur);
        if ((int)cur.Width != pxW_ || (int)cur.Height != pxH_) {
            if (FAILED(swap_->ResizeBuffers(backCount_, (UINT)pxW_, (UINT)pxH_,
                                            DXGI_FORMAT_B8G8R8A8_UNORM, 0)))
                return false;
        }
        for (UINT i = 0; i < backCount_; ++i) {
            if (FAILED(swap_->GetBuffer(i, IID_PPV_ARGS(&back_[i])))) return false;
        }
    }

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)pxW_;
    td.Height = (UINT)pxH_;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device_->CreateTexture2D(&td, nullptr, &scene_))) return false;
    if (FAILED(device_->CreateRenderTargetView(scene_.Get(), nullptr, &sceneRTV_))) return false;
    if (FAILED(device_->CreateShaderResourceView(scene_.Get(), nullptr, &sceneSRV_)))
        return false;

    // 起点必须全透明：之后只重绘脏区，没画到的地方不能残留上一次尺寸的内容
    const float zero[4] = { 0.f, 0.f, 0.f, 0.f };
    ctx_->ClearRenderTargetView(sceneRTV_.Get(), zero);
    return true;
}

bool RenderCore::CreateStates() {
    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;          // 预乘
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(device_->CreateBlendState(&bd, &blendPremul_))) return false;

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;      // 条带朝向不可靠，绝不剔
    rd.ScissorEnable = TRUE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(device_->CreateRasterizerState(&rd, &rast_))) return false;

    D3D11_DEPTH_STENCIL_DESC dd = {};
    dd.DepthEnable = FALSE;
    dd.StencilEnable = FALSE;
    if (FAILED(device_->CreateDepthStencilState(&dd, &depthOff_))) return false;

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device_->CreateSamplerState(&sd, &sampLinear_))) return false;

    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    if (FAILED(device_->CreateSamplerState(&sd, &sampPoint_))) return false;

    D3D11_BUFFER_DESC cb = {};
    cb.ByteWidth = sizeof(GlobalsCB);
    cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device_->CreateBuffer(&cb, nullptr, &globals_))) return false;

    cb.ByteWidth = sizeof(PostCB);
    if (FAILED(device_->CreateBuffer(&cb, nullptr, &blurCB_))) return false;
    return true;
}

bool RenderCore::CreatePipeline() {
    ComPtr<ID3DBlob> vsb, psb;
    if (!Compile(kMainHlsl, "VSMain", "vs_5_0", &vsb)) return false;
    if (!Compile(kMainHlsl, "PSMain", "ps_5_0", &psb)) return false;
    if (FAILED(device_->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr,
                                           &vs_)))
        return false;
    if (FAILED(device_->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr,
                                          &ps_)))
        return false;

    ComPtr<ID3DBlob> pvsb, ppsb;
    if (!Compile(kPostHlsl, "VSFull", "vs_5_0", &pvsb)) return false;
    if (!Compile(kPostHlsl, "PSFull", "ps_5_0", &ppsb)) return false;
    if (FAILED(device_->CreateVertexShader(pvsb->GetBufferPointer(), pvsb->GetBufferSize(), nullptr,
                                           &blurVS_)))
        return false;
    if (FAILED(device_->CreatePixelShader(ppsb->GetBufferPointer(), ppsb->GetBufferSize(), nullptr,
                                          &blurPS_)))
        return false;
    return true;
}

bool RenderCore::Create(HWND hwnd, bool comp, int pxW, int pxH, float dpi) {
    hwnd_ = hwnd;
    comp_ = comp;
    pxW_ = pxW > 0 ? pxW : 1;
    pxH_ = pxH > 0 ? pxH : 1;
    dpi_ = dpi > 0.f ? dpi : 96.f;

    wchar_t env[8] = {};
    if (GetEnvironmentVariableW(L"XGUI_D3D_SOLID", env, 8)) debugPad_ = (float)_wtoi(env);

    if (!CreateDevice()) return false;
    if (!CreatePipeline()) return false;
    if (!CreateStates()) return false;
    if (hwnd && !CreateSwapchain(hwnd, comp)) return false;
    if (!CreateTargets()) return false;
    if (!CreateImageAtlas(kImageSide)) return false;
    return true;
}

void RenderCore::Shutdown() {
    batch_.clear();
    glyphs_.clear();
    images_.clear();
    imageSrc_.clear();
    atlasSRV_.Reset();
    atlasTex_.Reset();
    imgSRV_.Reset();
    imgTex_.Reset();
    matSRV_.Reset();
    matTex_.Reset();
    blurASRV_.Reset();
    blurBSRV_.Reset();
    blurARTV_.Reset();
    blurBRTV_.Reset();
    blurA_.Reset();
    blurB_.Reset();
    sceneSRV_.Reset();
    sceneRTV_.Reset();
    scene_.Reset();
    for (UINT i = 0; i < 2; ++i) back_[i].Reset();
    swap_.Reset();
    compVisual_.Reset();
    compTarget_.Reset();
    compDevice_.Reset();
    ps_.Reset();
    vs_.Reset();
    blurPS_.Reset();
    blurVS_.Reset();
    instBuf_.Reset();
    globals_.Reset();
    blurCB_.Reset();
    blendPremul_.Reset();
    rast_.Reset();
    depthOff_.Reset();
    sampLinear_.Reset();
    sampPoint_.Reset();
    ctx_.Reset();
    device_.Reset();
}

bool RenderCore::Resize(int pxW, int pxH, float dpi) {
    if (pxW < 1) pxW = 1;
    if (pxH < 1) pxH = 1;
    pxW_ = pxW;
    pxH_ = pxH;
    dpi_ = dpi > 0.f ? dpi : 96.f;
    ClearGlyphAtlas();
    return CreateTargets();
}

// ---------------------------------------------------------------- 帧

bool RenderCore::EnsureInstanceBuffer(size_t count) {
    if (count <= instCapacity_ && instBuf_) return true;
    size_t cap = 4096;
    while (cap < count) cap *= 2;

    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = (UINT)(sizeof(Inst) * cap);
    // 不用 DYNAMIC：动态缓冲和「同时当着色器资源读」这条路在部分驱动上建视图会失败，
    // 改成 DEFAULT + UpdateSubresource，一帧几百 KB 的上传不值得为它冒险
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    bd.CPUAccessFlags = 0;
    bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    bd.StructureByteStride = sizeof(Inst);
    ComPtr<ID3D11Buffer> nb;
    if (FAILED(device_->CreateBuffer(&bd, nullptr, &nb))) {
        RLog("instance buffer create failed cap=%zu", cap);
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = DXGI_FORMAT_UNKNOWN;
    sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    sd.Buffer.FirstElement = 0;
    sd.Buffer.NumElements = (UINT)cap;
    ComPtr<ID3D11ShaderResourceView> srv;
    HRESULT hrv = device_->CreateShaderResourceView(nb.Get(), &sd, &srv);
    if (FAILED(hrv) || !srv) {
        RLog("instance srv failed hr=0x%08lX", (unsigned long)hrv);
        return false;
    }
    instBuf_ = nb;
    instSRV_ = srv;
    instCapacity_ = cap;
    return true;
}

void RenderCore::BindPipeline(int pxW, int pxH, const Rect& scissorPx) {
    ID3D11RenderTargetView* rtv = sceneRTV_.Get();
    ctx_->OMSetRenderTargets(1, &rtv, nullptr);
    D3D11_VIEWPORT vp = { 0.f, 0.f, (float)pxW, (float)pxH, 0.f, 1.f };
    ctx_->RSSetViewports(1, &vp);

    D3D11_RECT r = { (LONG)scissorPx.x, (LONG)scissorPx.y, (LONG)scissorPx.R(),
                     (LONG)scissorPx.B() };
    ctx_->RSSetScissorRects(1, &r);

    const float blendFactor[4] = { 0.f, 0.f, 0.f, 0.f };
    ctx_->OMSetBlendState(blendPremul_.Get(), blendFactor, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthOff_.Get(), 0);
    ctx_->RSSetState(rast_.Get());

    ctx_->IASetPrimitiveTopology(kQuadTopology);
    ctx_->IASetInputLayout(nullptr);
    ctx_->VSSetShader(vs_.Get(), nullptr, 0);
    ctx_->PSSetShader(ps_.Get(), nullptr, 0);

    GlobalsCB g = { { (float)pxW, (float)pxH }, Scale(), debugPad_ };
    D3D11_MAPPED_SUBRESOURCE m = {};
    if (SUCCEEDED(ctx_->Map(globals_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        memcpy(m.pData, &g, sizeof(g));
        ctx_->Unmap(globals_.Get(), 0);
    }
    ID3D11Buffer* cbs[2] = { globals_.Get(), nullptr };
    ctx_->VSSetConstantBuffers(0, 1, cbs);
    ctx_->PSSetConstantBuffers(0, 1, cbs);

    // 用显式局部变量，不走 ComPtr 的 operator&：那条路径会在拿地址的同时
    // 把成员重置掉，表现就是"实例数据读出来全是 0"
    ID3D11ShaderResourceView* instView = instSRV_.Get();
    ctx_->VSSetShaderResources(0, 1, &instView);
    ID3D11ShaderResourceView* srvs[5] = { instSRV_.Get(), atlasSRV_.Get(), imgSRV_.Get(),
                                          matSRV_.Get(), acrSRV_.Get() };
    ctx_->PSSetShaderResources(0, 5, srvs);
    ID3D11SamplerState* samps[2] = { sampPoint_.Get(), sampLinear_.Get() };
    ctx_->PSSetSamplers(0, 2, samps);
}

void RenderCore::BeginFrame(const Rect& dirtyDip) {
    if (!Ready()) return;
    batch_.clear();
    frameScissor_ = dirtyDip;
    frameOpen_ = true;
    frameDropped_ = false;

    const float scale = Scale();
    int l = (int)std::floor(dirtyDip.x * scale);
    int t = (int)std::floor(dirtyDip.y * scale);
    int r = (int)std::ceil(dirtyDip.R() * scale);
    int b = (int)std::ceil(dirtyDip.B() * scale);
    frameScissorPx_ = Rect((float)(std::max)(0, l), (float)(std::max)(0, t),
                           (float)((std::min)(pxW_, r) - (std::max)(0, l)),
                           (float)((std::min)(pxH_, b) - (std::max)(0, t)));

    if (!EnsureInstanceBuffer(4096)) {
        frameOpen_ = false;
        return;
    }
    frameInst_.clear();
    BindPipeline(pxW_, pxH_, frameScissorPx_);
    mapOffset_ = 0;
    mapped_ = true;
}

void RenderCore::FlushBatch() {
    if (!frameOpen_ || batch_.empty()) return;

    size_t n = batch_.size();
    if (mapOffset_ + n > instCapacity_) {
        // 一帧实例超额：后半截宁可丢也不重排（画面缺一块好过卡死）
        frameDropped_ = true;
        batch_.clear();
        return;
    }

    auto t0 = std::chrono::steady_clock::now();
    const size_t start = frameInst_.size();
    frameInst_.insert(frameInst_.end(), batch_.begin(), batch_.end());
    // 必须给 box：box 为空表示"整个资源"，源指针就得有整块那么大，
    // 否则 UpdateSubresource 会照着资源尺寸往下读，直接越界
    D3D11_BOX box = {};
    box.right = (UINT)(frameInst_.size() * sizeof(Inst));
    box.bottom = 1;
    box.back = 1;
    ctx_->UpdateSubresource(instBuf_.Get(), 0, &box, frameInst_.data(), 0, 0);
    auto t1 = std::chrono::steady_clock::now();
    stats_.uploadMs += std::chrono::duration<double, std::milli>(t1 - t0).count();

    // 资源可能在 BeginFrame 之后才第一次创建（首帧的字形图集、Mica 材质纹理、
    // Acrylic 纹理都是这时候才有的），而 BindPipeline 绑的是当时的指针——那时全是
    // 空。不重绑的话，第一帧的文字和材质会整片消失，第二帧才出现。
    // UpdateSubresource 之后重绑一次最省心，五个指针而已。
    ID3D11ShaderResourceView* instView = instSRV_.Get();
    ctx_->VSSetShaderResources(0, 1, &instView);
    ID3D11ShaderResourceView* srvs[5] = { instSRV_.Get(), atlasSRV_.Get(), imgSRV_.Get(),
                                          matSRV_.Get(), acrSRV_.Get() };
    ctx_->PSSetShaderResources(0, 5, srvs);

    ctx_->DrawInstanced(4, (UINT)n, 0, (UINT)start);
    stats_.instances += (uint32_t)n;
    stats_.drawCalls++;
    stats_.batches++;

    mapOffset_ += n;
    batch_.clear();
}

void RenderCore::EndFrame() {
    if (!frameOpen_) return;
    FlushBatch();
    mapped_ = false;
    ID3D11ShaderResourceView* none[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
    ctx_->PSSetShaderResources(0, 5, none);
    frameOpen_ = false;

    ComPtr<ID3D11InfoQueue> iq;
    if (SUCCEEDED(device_.As(&iq)) && iq) {
        UINT64 n = iq->GetNumStoredMessages();
        for (UINT64 i = 0; i < n && i < 64; ++i) {
            SIZE_T len = 0;
            if (FAILED(iq->GetMessage(i, nullptr, &len)) || !len) continue;
            std::vector<char> buf(len);
            D3D11_MESSAGE* msg = (D3D11_MESSAGE*)buf.data();
            if (SUCCEEDED(iq->GetMessage(i, msg, &len)))
                RLog("d3d-frame sev=%d: %.*s", (int)msg->Severity,
                     (int)msg->DescriptionByteLength, msg->pDescription);
        }
        iq->ClearStoredMessages();
    }
}

UINT RenderCore::CurrentBufferIndex() {
    if (!swap_) return 0;
    ComPtr<IDXGISwapChain3> sc3;
    if (SUCCEEDED(swap_.As(&sc3)) && sc3) return sc3->GetCurrentBackBufferIndex();
    return 0;
}

void RenderCore::Present() {
    if (!swap_) return;
    // 合成交换链的后备缓冲不能可靠地局部更新，统一整帧拷
    for (UINT i = 0; i < backCount_; ++i) {
        if (back_[i] && scene_) ctx_->CopyResource(back_[i].Get(), scene_.Get());
    }
    HRESULT hr = swap_->Present(1, 0);
    if (FAILED(hr)) RLog("Present hr=0x%08lX", (unsigned long)hr);
    if (comp_ && compDevice_) compDevice_->Commit();
}

bool RenderCore::CopyScene(int l, int t, int w, int h, ID3D11Texture2D* dst) {
    if (!scene_ || !dst || w <= 0 || h <= 0) return false;
    D3D11_BOX box = { (UINT)l, (UINT)t, 0, (UINT)(l + w), (UINT)(t + h), 1 };
    ctx_->CopySubresourceRegion(dst, 0, 0, 0, 0, scene_.Get(), 0, &box);
    return true;
}

// ---------------------------------------------------------------- 字形图集

bool RenderCore::AllocGlyphSlot(int w, int h, int* outX, int* outY) {
    if (w <= 0 || h <= 0 || w > kAtlasSide || h > kAtlasSide) return false;
    // 先试已有的 shelf
    for (Shelf& s : atlasShelves_) {
        if (s.h >= h && s.x + w <= kAtlasSide) {
            *outX = s.x;
            *outY = s.y;
            s.x += w + 1;
            return true;
        }
    }
    if (atlasUsedH_ + h > kAtlasSide) return false;
    atlasShelves_.push_back(Shelf{ atlasUsedH_, h, w + 1 });
    *outX = 0;
    *outY = atlasUsedH_;
    atlasUsedH_ += h + 1;
    return true;
}

bool RenderCore::UploadGlyph(int x, int y, int w, int h, const uint8_t* r8) {
    if (!atlasTex_) return false;
    D3D11_BOX box = { (UINT)x, (UINT)y, 0, (UINT)(x + w), (UINT)(y + h), 1 };
    ctx_->UpdateSubresource(atlasTex_.Get(), 0, &box, r8, (UINT)w, 0);
    return true;
}

bool RenderCore::BakedGlyph(uint64_t glyphKey, const void* opaqueFace, uint16_t glyphIndex,
                            float emPx, GlyphSprite* out) {
    auto it = glyphs_.find(glyphKey);
    if (it != glyphs_.end()) {
        *out = it->second.sprite;
        return true;
    }
    if (!atlasTex_) {
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = kAtlasSide;
        td.Height = kAtlasSide;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&td, nullptr, &atlasTex_))) return false;
        if (FAILED(device_->CreateShaderResourceView(atlasTex_.Get(), nullptr, &atlasSRV_)))
            return false;
        atlasShelves_.clear();
        atlasUsedH_ = 0;
    }

    IDWriteFontFace* face = (IDWriteFontFace*)const_cast<void*>(opaqueFace);
    if (!face) { ++glyphFail_; return false; }

    UINT16 gi = glyphIndex;
    FLOAT adv = emPx;
    DWRITE_GLYPH_RUN gr = {};
    gr.fontFace = face;
    gr.fontEmSize = emPx;
    gr.glyphCount = 1;
    gr.glyphIndices = &gi;
    gr.glyphAdvances = &adv;

    // 渲染模式只能显式给：这台机器上 DWRITE_RENDERING_MODE_DEFAULT
    // 会让 CreateGlyphRunAnalysis 直接甩 E_INVALIDARG，参数全合法也没用。
    // 优先 NATURAL_SYMMETRIC：笔画的边缘是左右对称的，合成成灰度之后不会一边
    // 实一边虚；NATURAL 在有 ClearType 调优的字体上会把竖直笔画压偏一侧。
    const DWRITE_RENDERING_MODE modes[] = {
        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_RENDERING_MODE_NATURAL,
        DWRITE_RENDERING_MODE_GDI_CLASSIC, DWRITE_RENDERING_MODE_ALIASED
    };
    ComPtr<IDWriteGlyphRunAnalysis> analysis;
    HRESULT hr = E_FAIL;
    for (DWRITE_RENDERING_MODE m : modes) {
        // 这个 SDK 里的重载是 (glyphRun, pixelsPerDip, transform, mode, measuring, x, y)
        // 字形和字号都装在 glyphRun 里；pixelsPerDip 传 1，emPx 直接就是物理像素
        hr = dwrite_->CreateGlyphRunAnalysis(&gr, 1.f, nullptr, m,
                                             DWRITE_MEASURING_MODE_NATURAL, 0.f, 0.f, &analysis);
        if (SUCCEEDED(hr)) break;
        analysis.Reset();
    }
    if (FAILED(hr) || !analysis) { ++glyphFail_; return false; }

    RECT b = {};
    if (FAILED(analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &b))) {
        ++glyphFail_;
        return false;
    }
    // 这里的宽高已经是物理像素宽，不是三倍子像素数
    const int tw = (int)(b.right - b.left);
    const int th = (int)(b.bottom - b.top);
    if (tw <= 0 || th <= 0) {
        // 空格这类没有墨迹的字形：记一条空记录，免得每帧重试
        GlyphSprite s;
        glyphs_[glyphKey] = GlyphEntry{ s };
        *out = s;
        return true;
    }

    std::vector<uint8_t> buf((size_t)tw * (size_t)th * 3);
    if (FAILED(analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &b, buf.data(),
                                            (UINT32)buf.size()))) {
        ++glyphFail_;
        return false;
    }

    // ClearType 的每个子像素只占 1/3 像素宽，所以合成灰度必须求平均：
    // 覆盖率守恒，边缘像素才不会跳成全黑。
    // 之前取最大值，等于把每个有墨的像素直接拉满，抗锯齿全被吃掉——
    // 观感就是"字是硬边贴上去的"，斜笔画和小字号尤其明显。
    // 平均之后再补一点点 gamma：sRGB 空间里的 1/3 覆盖读起来比线性亮度淡，
    // 不补的话细笔画（宋体的横、小字号的撇）会显得虚。
    std::vector<uint8_t> gray((size_t)tw * (size_t)th);
    for (size_t i = 0; i < gray.size(); ++i) {
        const size_t o = i * 3;
        const int avg = (buf[o] + buf[o + 1] + buf[o + 2] + 1) / 3;
        gray[i] = kCoverLut.v[avg];
    }

    int ax = 0, ay = 0;
    if (!AllocGlyphSlot(tw, th, &ax, &ay)) {
        // 图集满了：整张重来。已缓存的字形全部作废，下一帧重新烘
        ClearGlyphAtlas();
        if (!AllocGlyphSlot(tw, th, &ax, &ay)) { ++glyphFail_; return false; }
    }
    if (!UploadGlyph(ax, ay, tw, th, gray.data())) { ++glyphFail_; return false; }

    GlyphSprite s;
    s.u0 = (float)ax / (float)kAtlasSide;
    s.v0 = (float)ay / (float)kAtlasSide;
    s.u1 = (float)(ax + tw) / (float)kAtlasSide;
    s.v1 = (float)(ay + th) / (float)kAtlasSide;
    s.w = (float)tw;
    s.h = (float)th;
    s.bearingX = (float)b.left;
    s.bearingY = (float)b.top;
    glyphs_[glyphKey] = GlyphEntry{ s };
    *out = s;
    return true;
}

void RenderCore::ClearGlyphAtlas() {
    glyphs_.clear();
    atlasShelves_.clear();
    atlasUsedH_ = 0;
    if (atlasTex_) {
        std::vector<uint8_t> zeros((size_t)kAtlasSide * kAtlasSide, 0);
        ctx_->UpdateSubresource(atlasTex_.Get(), 0, nullptr, zeros.data(), (UINT)kAtlasSide, 0);
    }
}

// ---------------------------------------------------------------- 位图图集

bool RenderCore::CreateImageAtlas(int side) {
    imgSRV_.Reset();
    imgTex_.Reset();
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)side;
    td.Height = (UINT)side;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device_->CreateTexture2D(&td, nullptr, &imgTex_))) return false;
    if (FAILED(device_->CreateShaderResourceView(imgTex_.Get(), nullptr, &imgSRV_))) return false;
    imgShelves_.clear();
    imgUsedH_ = 0;
    images_.clear();
    return true;
}

bool RenderCore::AllocImageSlot(int w, int h, int* outX, int* outY) {
    if (w <= 0 || h <= 0 || w > kImageSide || h > kImageSide) return false;
    for (Shelf& s : imgShelves_) {
        if (s.h >= h && s.x + w <= kImageSide) {
            *outX = s.x;
            *outY = s.y;
            s.x += w + 1;
            return true;
        }
    }
    if (imgUsedH_ + h > kImageSide) return false;
    imgShelves_.push_back(Shelf{ imgUsedH_, h, w + 1 });
    *outX = 0;
    *outY = imgUsedH_;
    imgUsedH_ += h + 1;
    return true;
}

bool RenderCore::UploadImage(int x, int y, int w, int h, const void* bgra, int stride) {
    if (!imgTex_) return false;
    if (stride <= 0) stride = w * 4;
    D3D11_BOX box = { (UINT)x, (UINT)y, 0, (UINT)(x + w), (UINT)(y + h), 1 };
    ctx_->UpdateSubresource(imgTex_.Get(), 0, &box, bgra, (UINT)stride, 0);
    return true;
}

bool RenderCore::RegisterImage(uint32_t handle, const void* pixels, int w, int h, int stride,
                               Rect* outUVpx) {
    auto it = images_.find(handle);
    if (it != images_.end()) {
        if (outUVpx) *outUVpx = it->second.uvpx;
        return true;
    }
    if (!imgTex_ && !CreateImageAtlas(kImageSide)) return false;
    if (stride <= 0) stride = w * 4;

    int x = 0, y = 0;
    if (!AllocImageSlot(w, h, &x, &y)) {
        // 图集塞满了：整张重建，从原始像素重新打包
        RLog("image atlas full at %dx%d, rebuilding", w, h);
        if (!CreateImageAtlas(kImageSide)) return false;
        for (auto& kv : imageSrc_) {
            int ix = 0, iy = 0;
            if (!AllocImageSlot(kv.second.w, kv.second.h, &ix, &iy)) continue;
            UploadImage(ix, iy, kv.second.w, kv.second.h, kv.second.bgra.data(),
                        kv.second.w * 4);
            ImageEntry e;
            e.uvpx = Rect((float)ix, (float)iy, (float)kv.second.w, (float)kv.second.h);
            images_[kv.first] = e;
        }
        if (!AllocImageSlot(w, h, &x, &y)) return false;
    }

    if (!UploadImage(x, y, w, h, pixels, stride)) return false;

    ImageEntry e;
    e.uvpx = Rect((float)x, (float)y, (float)w, (float)h);
    images_[handle] = e;

    ImageSource src;
    src.w = w;
    src.h = h;
    src.bgra.resize((size_t)w * h * 4);
    for (int row = 0; row < h; ++row)
        memcpy(src.bgra.data() + (size_t)row * w * 4, (const uint8_t*)pixels + (size_t)row * stride,
               (size_t)w * 4);
    imageSrc_[handle] = std::move(src);

    if (outUVpx) *outUVpx = e.uvpx;
    return true;
}

bool RenderCore::ImageUV(uint32_t handle, Rect* outUVpx) const {
    auto it = images_.find(handle);
    if (it == images_.end()) return false;
    if (outUVpx) *outUVpx = it->second.uvpx;
    return true;
}

void RenderCore::ClearImages() {
    images_.clear();
    imageSrc_.clear();
    CreateImageAtlas(kImageSide);
}

// ---------------------------------------------------------------- 材质纹理

bool RenderCore::EnsureMaterialTexture(int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (matTex_ && matW_ == w && matH_ == h) return true;
    matSRV_.Reset();
    matRTV_.Reset();
    matTex_.Reset();
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)w;
    td.Height = (UINT)h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    if (FAILED(device_->CreateTexture2D(&td, nullptr, &matTex_))) return false;
    if (FAILED(device_->CreateShaderResourceView(matTex_.Get(), nullptr, &matSRV_))) return false;
    if (FAILED(device_->CreateRenderTargetView(matTex_.Get(), nullptr, &matRTV_))) return false;
    matW_ = w;
    matH_ = h;
    hasMat_ = false;
    return true;
}

bool RenderCore::EnsureAcrylicTexture(int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (acrTex_ && acrW_ == w && acrH_ == h) return true;
    acrSRV_.Reset();
    acrRTV_.Reset();
    acrTex_.Reset();
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)w;
    td.Height = (UINT)h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    if (FAILED(device_->CreateTexture2D(&td, nullptr, &acrTex_))) return false;
    if (FAILED(device_->CreateShaderResourceView(acrTex_.Get(), nullptr, &acrSRV_))) return false;
    if (FAILED(device_->CreateRenderTargetView(acrTex_.Get(), nullptr, &acrRTV_))) return false;
    acrW_ = w;
    acrH_ = h;
    return true;
}

bool RenderCore::UploadAcrylic(const void* bgra, int w, int h, int stride, int dstX, int dstY) {
    if (!acrTex_ || !bgra) return false;
    if (stride <= 0) stride = w * 4;
    if (dstX < 0 || dstY < 0 || dstX + w > acrW_ || dstY + h > acrH_) return false;
    D3D11_BOX box = { (UINT)dstX, (UINT)dstY, 0, (UINT)(dstX + w), (UINT)(dstY + h), 1 };
    ctx_->UpdateSubresource(acrTex_.Get(), 0, &box, bgra, (UINT)stride, 0);
    return true;
}

bool RenderCore::UploadMaterial(const void* bgra, int w, int h, int stride, int dstX, int dstY) {
    if (!matTex_ || !bgra) return false;
    if (stride <= 0) stride = w * 4;
    if (dstX < 0 || dstY < 0 || dstX + w > matW_ || dstY + h > matH_) return false;
    D3D11_BOX box = { (UINT)dstX, (UINT)dstY, 0, (UINT)(dstX + w), (UINT)(dstY + h), 1 };
    ctx_->UpdateSubresource(matTex_.Get(), 0, &box, bgra, (UINT)stride, 0);
    return true;
}

// ---------------------------------------------------------------- 模糊

bool RenderCore::EnsureBlurTargets(int w, int h) {
    if (blurA_ && blurW_ == w && blurH_ == h) return true;
    blurASRV_.Reset();
    blurBSRV_.Reset();
    blurARTV_.Reset();
    blurBRTV_.Reset();
    blurA_.Reset();
    blurB_.Reset();

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)w;
    td.Height = (UINT)h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(device_->CreateTexture2D(&td, nullptr, &blurA_))) return false;
    if (FAILED(device_->CreateTexture2D(&td, nullptr, &blurB_))) return false;
    if (FAILED(device_->CreateRenderTargetView(blurA_.Get(), nullptr, &blurARTV_))) return false;
    if (FAILED(device_->CreateRenderTargetView(blurB_.Get(), nullptr, &blurBRTV_))) return false;
    if (FAILED(device_->CreateShaderResourceView(blurA_.Get(), nullptr, &blurASRV_))) return false;
    if (FAILED(device_->CreateShaderResourceView(blurB_.Get(), nullptr, &blurBSRV_))) return false;
    blurW_ = w;
    blurH_ = h;
    return true;
}

ID3D11ShaderResourceView* RenderCore::BlurTexture(ID3D11ShaderResourceView* src, int srcW,
                                                  int srcH, float sigmaPx) {
    if (!src || srcW <= 0 || srcH <= 0) return nullptr;

    // 先降采样再糊：糊过的东西没有高频，省下来的填充率是纯赚
    int dw = srcW >= 64 ? (srcW + 3) / 4 : srcW;
    int dh = srcH >= 64 ? (srcH + 3) / 4 : srcH;
    if (!EnsureBlurTargets(dw, dh)) return nullptr;

    const float clear[4] = { 0.f, 0.f, 0.f, 0.f };
    ctx_->IASetPrimitiveTopology(kQuadTopology);
    ctx_->IASetInputLayout(nullptr);
    ctx_->VSSetShader(blurVS_.Get(), nullptr, 0);
    ctx_->PSSetShader(blurPS_.Get(), nullptr, 0);
    ctx_->PSSetSamplers(0, 1, &sampLinear_);
    ID3D11Buffer* cbs[1] = { blurCB_.Get() };
    ctx_->VSSetConstantBuffers(0, 1, cbs);
    ctx_->PSSetConstantBuffers(0, 1, cbs);

    auto run = [&](ID3D11RenderTargetView* rtv, ID3D11ShaderResourceView* input, float tx,
                   float ty, float dx, float dy, float sigma, float mode) {
        ID3D11RenderTargetView* targets[1] = { rtv };
        ctx_->OMSetRenderTargets(1, targets, nullptr);
        D3D11_VIEWPORT vp = { 0.f, 0.f, (float)dw, (float)dh, 0.f, 1.f };
        ctx_->RSSetViewports(1, &vp);
        const float bf[4] = { 0.f, 0.f, 0.f, 0.f };
        ctx_->OMSetBlendState(nullptr, bf, 0xFFFFFFFF);
        ctx_->OMSetDepthStencilState(depthOff_.Get(), 0);
        D3D11_RECT full = { 0, 0, (LONG)dw, (LONG)dh };
        ctx_->RSSetScissorRects(1, &full);

        PostCB cb = { { tx, ty }, { dx, dy }, sigma, mode, { 0.f, 0.f } };
        D3D11_MAPPED_SUBRESOURCE m = {};
        if (SUCCEEDED(ctx_->Map(blurCB_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            memcpy(m.pData, &cb, sizeof(cb));
            ctx_->Unmap(blurCB_.Get(), 0);
        }
        ID3D11ShaderResourceView* srv[1] = { input };
        ctx_->PSSetShaderResources(0, 1, srv);
        ctx_->DrawInstanced(4, 1, 0, 0);
        ID3D11ShaderResourceView* none[1] = { nullptr };
        ctx_->PSSetShaderResources(0, 1, none);
    };

    const float stx = 1.f / (float)srcW, sty = 1.f / (float)srcH;
    run(blurARTV_.Get(), src, stx, sty, 0.f, 0.f, 0.f, 0.f);       // 降采样
    const float sigmaDs = (std::max)(0.5f, sigmaPx * 0.25f);
    run(blurBRTV_.Get(), blurASRV_.Get(), 1.f / dw, 1.f / dh, 1.f, 0.f, sigmaDs, 1.f);
    run(blurARTV_.Get(), blurBSRV_.Get(), 1.f / dw, 1.f / dh, 0.f, 1.f, sigmaDs, 1.f);

    // 恢复主管线状态
    BindPipeline(pxW_, pxH_, frameScissorPx_);
    return blurASRV_.Get();
}

bool RenderCore::BlitTo(ID3D11RenderTargetView* rtv, ID3D11ShaderResourceView* src, int tw,
                        int th) {
    if (!rtv || !src || tw <= 0 || th <= 0) return false;

    ctx_->IASetPrimitiveTopology(kQuadTopology);
    ctx_->IASetInputLayout(nullptr);
    ctx_->VSSetShader(blurVS_.Get(), nullptr, 0);
    ctx_->PSSetShader(blurPS_.Get(), nullptr, 0);
    ctx_->PSSetSamplers(0, 1, &sampLinear_);
    ID3D11Buffer* cbs[1] = { blurCB_.Get() };
    ctx_->VSSetConstantBuffers(0, 1, cbs);
    ctx_->PSSetConstantBuffers(0, 1, cbs);

    ctx_->OMSetRenderTargets(1, &rtv, nullptr);
    D3D11_VIEWPORT vp = { 0.f, 0.f, (float)tw, (float)th, 0.f, 1.f };
    ctx_->RSSetViewports(1, &vp);
    const float bf[4] = { 0.f, 0.f, 0.f, 0.f };
    ctx_->OMSetBlendState(nullptr, bf, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthOff_.Get(), 0);
    D3D11_RECT full = { 0, 0, (LONG)tw, (LONG)th };
    ctx_->RSSetScissorRects(1, &full);

    PostCB cb = { { 1.f, 1.f }, { 0.f, 0.f }, 0.f, 2.f, { 0.f, 0.f } };
    D3D11_MAPPED_SUBRESOURCE m = {};
    if (SUCCEEDED(ctx_->Map(blurCB_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        memcpy(m.pData, &cb, sizeof(cb));
        ctx_->Unmap(blurCB_.Get(), 0);
    }
    ID3D11ShaderResourceView* srv[1] = { src };
    ctx_->PSSetShaderResources(0, 1, srv);
    ctx_->DrawInstanced(4, 1, 0, 0);
    ID3D11ShaderResourceView* none[1] = { nullptr };
    ctx_->PSSetShaderResources(0, 1, none);
    return true;
}

// 材质烘焙：源图先在四分之一尺寸上糊，再拉伸进目标纹理。
// sigmaPx 传 0 就只做一次拷贝（Acrylic 退化、Mica 不糊的情况）。
bool RenderCore::BakeMaterialPass(ID3D11ShaderResourceView* src, int sw, int sh, float sigmaPx,
                                  bool acrylic) {
    if (!src) return false;
    const bool ok = acrylic ? EnsureAcrylicTexture(pxW_, pxH_) : EnsureMaterialTexture(pxW_, pxH_);
    if (!ok) return false;

    ID3D11RenderTargetView* rtv = acrylic ? acrRTV_.Get() : matRTV_.Get();
    ID3D11ShaderResourceView* inp = src;
    int iw = sw, ih = sh;

    if (sigmaPx > 0.f) {
        if (ID3D11ShaderResourceView* blurred = BlurTexture(src, sw, sh, sigmaPx)) {
            // BlurTexture 在 1/4 尺寸上出图
            inp = blurred;
            iw = sw >= 64 ? (sw + 3) / 4 : sw;
            ih = sh >= 64 ? (sh + 3) / 4 : sh;
        }
    }
    BlitTo(rtv, inp, pxW_, pxH_);
    if (!acrylic) hasMat_ = true;

    BindPipeline(pxW_, pxH_, frameScissorPx_);
    return true;
}

// ---------------------------------------------------------------- 读回
bool RenderCore::ReadScene(std::vector<uint8_t>* bgra, int* w, int* h) {
    if (!scene_ || !bgra) return false;
    D3D11_TEXTURE2D_DESC sd = {};
    scene_->GetDesc(&sd);

    D3D11_TEXTURE2D_DESC stageDesc = sd;
    stageDesc.Usage = D3D11_USAGE_STAGING;
    stageDesc.BindFlags = 0;
    stageDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stageDesc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> stage;
    if (FAILED(device_->CreateTexture2D(&stageDesc, nullptr, &stage))) return false;
    ctx_->CopyResource(stage.Get(), scene_.Get());
    ctx_->Flush();

    D3D11_MAPPED_SUBRESOURCE m = {};
    if (FAILED(ctx_->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;
    bgra->resize((size_t)sd.Width * sd.Height * 4);
    for (UINT y = 0; y < sd.Height; ++y) {
        memcpy(bgra->data() + (size_t)y * sd.Width * 4,
               (const uint8_t*)m.pData + (size_t)y * m.RowPitch, (size_t)sd.Width * 4);
    }
    ctx_->Unmap(stage.Get(), 0);
    if (w) *w = (int)sd.Width;
    if (h) *h = (int)sd.Height;
    return true;
}

bool RenderCore::ReadBackBuffer(UINT index, std::vector<uint8_t>* bgra) {
    if (!bgra || index >= backCount_ || !back_[index]) return false;
    D3D11_TEXTURE2D_DESC sd = {};
    back_[index]->GetDesc(&sd);

    D3D11_TEXTURE2D_DESC stageDesc = sd;
    stageDesc.Usage = D3D11_USAGE_STAGING;
    stageDesc.BindFlags = 0;
    stageDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stageDesc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> stage;
    if (FAILED(device_->CreateTexture2D(&stageDesc, nullptr, &stage))) return false;
    ctx_->CopyResource(stage.Get(), back_[index].Get());
    ctx_->Flush();

    D3D11_MAPPED_SUBRESOURCE m = {};
    if (FAILED(ctx_->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;
    bgra->resize((size_t)sd.Width * sd.Height * 4);
    for (UINT y = 0; y < sd.Height; ++y) {
        memcpy(bgra->data() + (size_t)y * sd.Width * 4,
               (const uint8_t*)m.pData + (size_t)y * m.RowPitch, (size_t)sd.Width * 4);
    }
    ctx_->Unmap(stage.Get(), 0);
    return true;
}

bool RenderCore::SaveTexturePng(ID3D11Texture2D* tex, const wchar_t* path) {
    if (!tex || !wic_) return false;
    D3D11_TEXTURE2D_DESC sd = {};
    tex->GetDesc(&sd);

    D3D11_TEXTURE2D_DESC stageDesc = sd;
    stageDesc.Usage = D3D11_USAGE_STAGING;
    stageDesc.BindFlags = 0;
    stageDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stageDesc.MiscFlags = 0;

    ComPtr<ID3D11Texture2D> stage;
    if (FAILED(device_->CreateTexture2D(&stageDesc, nullptr, &stage))) return false;
    ctx_->CopyResource(stage.Get(), tex);
    ctx_->Flush();

    D3D11_MAPPED_SUBRESOURCE m = {};
    if (FAILED(ctx_->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;

    bool ok = false;
    ComPtr<IWICStream> stream;
    if (SUCCEEDED(wic_->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromFilename(path, GENERIC_WRITE))) {
        ComPtr<IWICBitmapEncoder> enc;
        if (SUCCEEDED(wic_->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache))) {
            ComPtr<IWICBitmapFrameEncode> frame;
            ComPtr<IPropertyBag2> bag;
            if (SUCCEEDED(enc->CreateNewFrame(&frame, &bag))) {
                frame->Initialize(bag.Get());
                frame->SetSize(sd.Width, sd.Height);
                WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
                frame->SetPixelFormat(&fmt);
                std::vector<BYTE> row((size_t)sd.Width * 4);
                for (UINT y = 0; y < sd.Height; ++y) {
                    memcpy(row.data(), (const BYTE*)m.pData + (size_t)y * m.RowPitch, row.size());
                    frame->WritePixels(1, (UINT)row.size(), (UINT)row.size(), row.data());
                }
                frame->Commit();
            }
            enc->Commit();
        }
        stream->Commit(STGC_DEFAULT);
        ok = true;
    }
    ctx_->Unmap(stage.Get(), 0);
    return ok;
}

bool RenderCore::SaveScenePng(const wchar_t* path) { return SaveTexturePng(scene_.Get(), path); }

} // namespace xgui
