// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 位图管道：WIC 解码 → 图集一张纹理。只做"文件 → 句柄"，不碰布局，
// 缩放模式与圆角都在 Image 控件里算。

#include "xgui/Renderer.h"

#include "d3d/RenderCore.h"

#include <wincodec.h>

#include <vector>

namespace xgui {

namespace {

constexpr uint32_t kInvalidHandle = 0xFFFFFFFFu;

bool EnsureWic(Microsoft::WRL::ComPtr<IWICImagingFactory>& wic) {
    if (wic) return true;
    Microsoft::WRL::ComPtr<IWICImagingFactory> f;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&f))))
        return false;
    wic = f;
    return true;
}

} // namespace

uint32_t Renderer::AddImagePixels(const void* bgra, int w, int h, int stride) {
    if (!core_ || !bgra || w <= 0 || h <= 0) return kInvalidHandle;
    if (stride <= 0) stride = w * 4;

    const uint32_t handle = (uint32_t)images_.size();
    Rect px;
    if (!core_->RegisterImage(handle, bgra, w, h, stride, &px)) return kInvalidHandle;

    ImageSlot slot;
    slot.atlasPx = px;
    slot.w = (float)w;
    slot.h = (float)h;
    slot.valid = true;
    images_.push_back(slot);
    return handle;
}

bool Renderer::ImageSize(uint32_t handle, float* w, float* h) const {
    if (handle >= images_.size() || !images_[handle].valid) return false;
    if (w) *w = images_[handle].w;
    if (h) *h = images_[handle].h;
    return true;
}

bool Renderer::ResolveImage(uint32_t handle, Rect* atlasPx, float* w, float* h) const {
    if (handle >= images_.size() || !images_[handle].valid) return false;
    if (atlasPx) *atlasPx = images_[handle].atlasPx;
    if (w) *w = images_[handle].w;
    if (h) *h = images_[handle].h;
    return true;
}

uint32_t Renderer::AddImageFile(const std::wstring& path) {
    auto it = imageIds_.find(path);
    if (it != imageIds_.end()) return it->second;
    if (!core_ || path.empty()) return kInvalidHandle;
    if (!EnsureWic(wic_)) return kInvalidHandle;

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(wic_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                               WICDecodeMetadataCacheOnDemand, &dec)))
        return kInvalidHandle;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, &frame))) return kInvalidHandle;

    // 统一转 32bpp PBGRA：预乘、保留 alpha，图集直接吃
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic_->CreateFormatConverter(&conv))) return kInvalidHandle;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
        return kInvalidHandle;

    UINT w = 0, h = 0;
    if (FAILED(conv->GetSize(&w, &h)) || w == 0 || h == 0) return kInvalidHandle;

    const UINT stride = w * 4;
    std::vector<uint8_t> buf((size_t)stride * h);
    if (FAILED(conv->CopyPixels(nullptr, stride, (UINT)buf.size(), buf.data())))
        return kInvalidHandle;

    const uint32_t handle = (uint32_t)images_.size();
    Rect px;
    if (!core_->RegisterImage(handle, buf.data(), (int)w, (int)h, (int)stride, &px))
        return kInvalidHandle;

    ImageSlot slot;
    slot.atlasPx = px;
    slot.w = (float)w;
    slot.h = (float)h;
    slot.valid = true;
    images_.push_back(slot);
    imageIds_[path] = handle;
    return handle;
}

} // namespace xgui
