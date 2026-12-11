// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 渲染器的外壳：设备生命周期、窗口/离屏模式、帧调度、读回。
// 绘制本身在 src/d3d/RenderCore，这里只负责把命令流喂过去。

#include "xgui/Renderer.h"

#include "d3d/RenderCore.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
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

} // namespace

Renderer::Renderer() : core_(std::make_unique<RenderCore>()) {}
Renderer::~Renderer() = default;

bool Renderer::Ready() const { return core_ && core_->Ready(); }
UINT Renderer::BackBufferCount() const { return core_ ? core_->BackBufferCount() : 0; }

bool Renderer::CreateDevices() {
    HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                     (IUnknown**)dwrite_.GetAddressOf());
    if (FAILED(hr)) {
        XLog(L"dwrite hr=0x%08lX", (unsigned long)hr);
        return false;
    }
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic_));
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

    pxW_ = cw > 0 ? cw : 1;
    pxH_ = chh > 0 ? chh : 1;
    dpi_ = dpi;

    if (!core_->Create(hwnd, comp_, pxW_, pxH_, dpi_)) {
        XLog(L"core create failed (%dx%d dpi=%.0f comp=%d)", pxW_, pxH_, dpi_, comp_ ? 1 : 0);
        return false;
    }
    fullDirty_ = true;
    return true;
}

bool Renderer::InitOffscreen(int pixelW, int pixelH, float dpi) {
    offscreen_ = true;
    comp_ = false;
    if (!CreateDevices()) return false;
    pxW_ = pixelW > 0 ? pixelW : 1;
    pxH_ = pixelH > 0 ? pixelH : 1;
    dpi_ = dpi > 0.f ? dpi : 96.f;
    if (!core_->Create(nullptr, false, pxW_, pxH_, dpi_)) {
        XLog(L"core create (offscreen) failed");
        return false;
    }
    fullDirty_ = true;
    return true;
}

bool Renderer::RecreateSize(int pixelW, int pixelH, float dpi) {
    if (pixelW < 1) pixelW = 1;
    if (pixelH < 1) pixelH = 1;
    pxW_ = pixelW;
    pxH_ = pixelH;
    dpi_ = dpi > 0.f ? dpi : 96.f;
    if (!core_ || !core_->Resize(pxW_, pxH_, dpi_)) return false;
    fullDirty_ = true;
    micaBaked_ = false;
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
    // 尺寸变化后 Mica 的铺法要重算
    micaBaked_ = false;
}

void Renderer::Draw(const DrawList& list, const Rect& dirty) {
    if (!core_ || dirty.Empty()) return;
    auto t0 = std::chrono::steady_clock::now();

    const Rect clip = dirty.Intersect(ClientRect());
    if (clip.Empty()) return;

    // 材质必须在开画之前准备好：Acrylic 采样的是"本帧之前"的画面
    auto tp0 = std::chrono::steady_clock::now();
    PrepareFrameMaterials(list);
    auto tp1 = std::chrono::steady_clock::now();
    stats_.preMs = std::chrono::duration<double, std::milli>(tp1 - tp0).count();

    core_->BeginFrame(clip);

    // 窗口底：Mica 铺在脏区下面，Acrylic 才糊得到它
    auto tb0 = std::chrono::steady_clock::now();
    DrawBackdrop(clip);
    auto tb1 = std::chrono::steady_clock::now();
    stats_.backdropMs = std::chrono::duration<double, std::milli>(tb1 - tb0).count();

    auto tc0 = std::chrono::steady_clock::now();
    ExecuteCmds(list, clip);
    auto tc1 = std::chrono::steady_clock::now();
    stats_.cmdsMs = std::chrono::duration<double, std::milli>(tc1 - tc0).count();

    auto te0 = std::chrono::steady_clock::now();
    core_->EndFrame();
    auto te1 = std::chrono::steady_clock::now();
    stats_.endDrawMs = std::chrono::duration<double, std::milli>(te1 - te0).count();
    stats_.lastHr = 0;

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

void Renderer::Present() {
    if (offscreen_ || !core_) return;
    if (pending_.empty()) return;
    stats_.dirtyRects = (uint32_t)pending_.size();
    pending_.clear();

    core_->Present();

    if (verifyPresent_) {
        for (UINT i = 0; i < core_->BackBufferCount(); ++i) VerifyBackBuffer(i);
    }
}

// 诊断：即将上屏的缓冲必须和场景纹理逐像素一致，否则屏幕上就是拼贴的旧内容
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
    FILE* f = _wfopen(L"xgui.log", L"a, ccs=UTF-8");
    if (f) {
        if (n) fwprintf(f, L"present-verify buffer=%u px=%lld bbox=%d,%d-%d,%d\n", index, n, l, t, r, b);
        else fwprintf(f, L"present-verify buffer=%u ok\n", index);
        fclose(f);
    }
}

void Renderer::ResetFrameStats() {
    stats_.drawCalls = 0;
    stats_.cmdsSkipped = 0;
    stats_.bakedShadows = 0;
}

bool Renderer::ReadPixels(std::vector<uint8_t>* bgra, int* outW, int* outH) {
    if (!core_) return false;
    return core_->ReadScene(bgra, outW, outH);
}

bool Renderer::ReadBackBuffer(uint32_t index, std::vector<uint8_t>* bgra) {
    if (!core_) return false;
    return core_->ReadBackBuffer(index, bgra);
}

bool Renderer::SavePng(const wchar_t* path) {
    if (!core_) return false;
    return core_->SaveScenePng(path);
}

} // namespace xgui
