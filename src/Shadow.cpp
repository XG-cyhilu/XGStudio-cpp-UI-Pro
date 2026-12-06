// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 阴影：按 (规格, 圆角, 尺寸) 烘焙成位图并缓存，动画只做缩放绘制，不重烘。

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>

#include <cmath>

namespace xgui {

namespace {

uint64_t ShadowKey(uint32_t spec, float radius, float w, float h) {
    uint32_t qw = (uint32_t)Clampf(w / 4.f + 0.5f, 0.f, 4095.f);
    uint32_t qh = (uint32_t)Clampf(h / 4.f + 0.5f, 0.f, 4095.f);
    uint32_t qr = (uint32_t)Clampf(radius * 2.f + 0.5f, 0.f, 1023.f);
    return ((uint64_t)spec << 34) | ((uint64_t)qw << 22) | ((uint64_t)qh << 10) | qr;
}

} // namespace

uint32_t Renderer::AddShadow(const ShadowSpec& spec) {
    wchar_t buf[256];
    std::wstring key;
    for (int i = 0; i < spec.count; ++i) {
        swprintf_s(buf, L"%.2f,%.2f,%.2f,%08X;",
                   spec.layers[i].sigma, spec.layers[i].dx, spec.layers[i].dy,
                   spec.layers[i].color.Key());
        key += buf;
    }
    auto it = shadowIds_.find(key);
    if (it != shadowIds_.end()) return it->second;

    uint32_t id = (uint32_t)shadowSpecs_.size();
    shadowSpecs_.push_back(spec);
    shadowIds_[key] = id;
    return id;
}

float Renderer::ShadowPad(uint32_t specId) const {
    if (specId >= shadowSpecs_.size()) return 0.f;
    const ShadowSpec& spec = shadowSpecs_[specId];
    float maxSigma = 0.f, maxOff = 0.f;
    for (int i = 0; i < spec.count; ++i) {
        maxSigma = (std::max)(maxSigma, spec.layers[i].sigma);
        maxOff = (std::max)(maxOff, (std::max)(std::abs(spec.layers[i].dx),
                                               std::abs(spec.layers[i].dy)));
    }
    return maxSigma * 3.f + maxOff + 2.f;
}

const Renderer::ShadowEntry* Renderer::GetShadow(uint32_t specId, float radius, float w, float h) {
    if (specId >= shadowSpecs_.size() || w <= 0.f || h <= 0.f) return nullptr;
    uint64_t key = ShadowKey(specId, radius, w, h);
    auto it = shadows_.find(key);
    if (it != shadows_.end()) {
        it->second.lastUse = ++clock_;
        return &it->second;
    }
    return BakeShadow(specId, shadowSpecs_[specId], radius, w, h);
}

const Renderer::ShadowEntry* Renderer::BakeShadow(uint32_t specId, const ShadowSpec& spec,
                                                  float radius, float w, float h) {
    if (!dc_ || !d2dFactory_ || !shadowFx_ || spec.count <= 0) return nullptr;

    float maxSigma = 0.f, maxOff = 0.f;
    for (int i = 0; i < spec.count; ++i) {
        maxSigma = (std::max)(maxSigma, spec.layers[i].sigma);
        maxOff = (std::max)(maxOff, (std::max)(std::abs(spec.layers[i].dx),
                                               std::abs(spec.layers[i].dy)));
    }
    // 3σ 之外基本无可见能量，再留 2 DIP 余量
    float pad = maxSigma * 3.f + maxOff + 2.f;
    float dipW = w + pad * 2.f;
    float dipH = h + pad * 2.f;
    float scale = Scale();

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi_, dpi_);
    D2D1_SIZE_U px = D2D1::SizeU((UINT)std::ceil(dipW * scale), (UINT)std::ceil(dipH * scale));

    Microsoft::WRL::ComPtr<ID2D1Bitmap1> src;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> dst;
    if (FAILED(dc_->CreateBitmap(px, nullptr, 0, &props, &src))) return nullptr;
    if (FAILED(dc_->CreateBitmap(px, nullptr, 0, &props, &dst))) return nullptr;

    // 形状层：只画 alpha，颜色交给效果
    dc_->SetTarget(src.Get());
    dc_->BeginDraw();
    dc_->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
    dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    {
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> white;
        dc_->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, 1.f), &white);
        float rx = std::min(radius, w * 0.5f);
        float ry = std::min(radius, h * 0.5f);
        dc_->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(pad, pad, pad + w, pad + h), rx, ry), white.Get());
    }
    dc_->EndDraw();

    // 逐层叠加
    dc_->SetTarget(dst.Get());
    dc_->BeginDraw();
    dc_->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
    dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    for (int i = 0; i < spec.count; ++i) {
        const ShadowLayer& L = spec.layers[i];
        shadowFx_->SetInput(0, src.Get());
        shadowFx_->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, L.sigma);
        D2D1_VECTOR_4F col = { L.color.r, L.color.g, L.color.b, L.color.a };
        shadowFx_->SetValue(D2D1_SHADOW_PROP_COLOR, col);
        ID2D1Image* out = nullptr;
        shadowFx_->GetOutput(&out);
        if (out) {
            dc_->DrawImage(out, D2D1::Point2F(L.dx, L.dy), D2D1_INTERPOLATION_MODE_LINEAR,
                           D2D1_COMPOSITE_MODE_SOURCE_OVER);
            out->Release();
        }
    }
    dc_->EndDraw();
    dc_->SetTarget(nullptr);

    // 缓存够大才敢留着：画廊一页几十个卡片，每个尺寸一份阴影位图。
    // 上限太低的话滚一遍回来就全被淘汰，接着就是几十毫秒的重新烘焙——
    // 那正是"滚起来一顿"的来源。
    if (shadows_.size() >= 320) {
        // 简单 LRU 淘汰：按最久没用来一批清掉 1/4，别一次一个地扫全表
        for (int n = 0; n < 80 && !shadows_.empty(); ++n) {
            uint64_t oldestKey = 0;
            uint64_t oldestTick = ~0ull;
            for (const auto& kv : shadows_) {
                if (kv.second.lastUse < oldestTick) {
                    oldestTick = kv.second.lastUse;
                    oldestKey = kv.first;
                }
            }
            shadows_.erase(oldestKey);
        }
    }

    uint64_t key = ShadowKey(specId, radius, w, h);
    ShadowEntry entry;
    entry.bmp = dst;
    entry.padDip = pad;
    entry.lastUse = ++clock_;
    stats_.bakedShadows++;
    auto& slot = shadows_[key];
    slot = entry;
    return &slot;
}

} // namespace xgui
