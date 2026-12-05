// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 位图管道：WIC 解码 → ID2D1Bitmap。只做"文件 → 句柄"，不碰布局，
// 缩放模式与圆角都在 Image 控件里算。

#include "xgui/Renderer.h"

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
    if (!dc_ || !bgra || w <= 0 || h <= 0) return kInvalidHandle;
    if (stride <= 0) stride = w * 4;

    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi_, dpi_);
    Microsoft::WRL::ComPtr<ID2D1Bitmap> bmp;
    if (FAILED(dc_->CreateBitmap(D2D1::SizeU((UINT32)w, (UINT32)h), bgra, (UINT32)stride, &props,
                                 &bmp)))
        return kInvalidHandle;

    images_.push_back(bmp);
    return (uint32_t)(images_.size() - 1);
}

bool Renderer::ImageSize(uint32_t handle, float* w, float* h) const {
    if (handle >= images_.size() || !images_[handle]) return false;
    D2D1_SIZE_F s = images_[handle]->GetSize();
    if (w) *w = s.width;
    if (h) *h = s.height;
    return true;
}

uint32_t Renderer::AddImageFile(const std::wstring& path) {
    auto it = imageIds_.find(path);
    if (it != imageIds_.end()) return it->second;
    if (!dc_ || path.empty()) return kInvalidHandle;
    if (!EnsureWic(wic_)) return kInvalidHandle;

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(wic_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                               WICDecodeMetadataCacheOnDemand, &dec)))
        return kInvalidHandle;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, &frame))) return kInvalidHandle;

    // 统一转 32bpp PBGRA：D2D 直接吃，且保留 alpha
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

    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi_, dpi_);
    Microsoft::WRL::ComPtr<ID2D1Bitmap> bmp;
    if (FAILED(dc_->CreateBitmap(D2D1::SizeU(w, h), buf.data(), stride, &props, &bmp)))
        return kInvalidHandle;

    images_.push_back(bmp);
    const uint32_t id = (uint32_t)(images_.size() - 1);
    imageIds_[path] = id;
    return id;
}

} // namespace xgui
