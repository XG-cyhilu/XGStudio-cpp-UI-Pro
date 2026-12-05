// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 命令执行：把 DrawList 翻译成 D2D 1.1 调用。画笔、几何全部走缓存，稳态零堆分配。

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>

namespace xgui {

ID2D1Geometry* Renderer::RoundClipGeometry(const Rect& r, float radius) {
    // 量化到 0.5 DIP，避免动画时几何缓存无限增长
    uint32_t rq = (uint32_t)(Clampf(radius, 0.f, 400.f) * 2.f + 0.5f);
    uint64_t key = ((uint64_t)(uint16_t)(int16_t)(r.w * 2.f + 0.5f) << 40) |
                   ((uint64_t)(uint16_t)(int16_t)(r.h * 2.f + 0.5f) << 24) |
                   ((uint64_t)rq << 1);
    auto it = clipGeoms_.find(key);
    if (it != clipGeoms_.end()) return it->second.Get();
    if (clipGeoms_.size() > 128) clipGeoms_.clear();

    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(0.f, 0.f, r.w, r.h),
                                             std::min(radius, r.w * 0.5f),
                                             std::min(radius, r.h * 0.5f));
    Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> geom;
    if (FAILED(d2dFactory_->CreateRoundedRectangleGeometry(rr, &geom))) return nullptr;
    auto& slot = clipGeoms_[key];
    slot = geom;
    return slot.Get();
}

void Renderer::PrebakeShadows(const DrawList& list) {
    for (const Cmd& k : list.cmds) {
        if (k.op != Op::Shadow) continue;
        Rect r(k.f[0], k.f[1], k.f[2], k.f[3]);
        GetShadow(k.a, k.f[4], r.w, r.h);
    }
}

void Renderer::ExecuteCmds(const DrawList& list, const Rect& clip) {
    clipKinds_.clear();

    for (const Cmd& k : list.cmds) {
        stats_.drawCalls++;
        switch (k.op) {
        case Op::FillRect: {
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            dc_->FillRectangle(D2D1::RectF(k.f[0], k.f[1], k.f[0] + k.f[2], k.f[1] + k.f[3]), b);
            break;
        }
        case Op::FillRound: {
            if (k.f[2] <= 0.f || k.f[3] <= 0.f) break;
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            float rx = std::min(k.f[4], k.f[2] * 0.5f);
            float ry = std::min(k.f[4], k.f[3] * 0.5f);
            dc_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(k.f[0], k.f[1], k.f[0] + k.f[2], k.f[1] + k.f[3]), rx, ry), b);
            break;
        }
        case Op::StrokeRound: {
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            float sw = k.f[5] > 0.f ? k.f[5] : 1.f;
            float sc = Scale() > 0.f ? Scale() : 1.f;

            // 描边吸到设备像素中心：奇数宽（1px）的边界要落在 X.5，偶数宽落在 X.0。
            // 不做这步的话 1 DIP 线会跨两个像素各 50%，整条边糊成 2px 灰带——
            // 这条是全局观感的地基，所有控件都吃。
            float swDev = std::round(sw * sc);
            bool oddPx = std::fmod(swDev, 2.f) > 0.5f;
            auto snap = [&](float v) {
                float d = v * sc;
                return (oddPx ? (std::floor(d) + 0.5f) : std::round(d)) / sc;
            };
            float l = snap(k.f[0]);
            float t = snap(k.f[1]);
            float r = snap(k.f[0] + k.f[2]);
            float bb = snap(k.f[1] + k.f[3]);
            float rx = std::min(k.f[4], (r - l) * 0.5f);
            float ry = std::min(k.f[4], (bb - t) * 0.5f);
            dc_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(l, t, r, bb), rx, ry), b, sw);
            break;
        }
        case Op::Shadow: {
            Rect r(k.f[0], k.f[1], k.f[2], k.f[3]);
            const ShadowEntry* e = GetShadow(k.a, k.f[4], r.w, r.h);
            if (!e) break;
            float scale = k.f[5] > 0.f ? k.f[5] : 1.f;
            float W = (r.w + e->padDip * 2.f) * scale;
            float H = (r.h + e->padDip * 2.f) * scale;
            Rect dest(r.CX() - W * 0.5f + e->shiftX, r.CY() - H * 0.5f + e->shiftY, W, H);
            dc_->DrawBitmap(e->bmp.Get(), dest.D2D(), 1.f, D2D1_INTERPOLATION_MODE_LINEAR,
                            D2D1::RectF(0.f, 0.f, e->bmp->GetSize().width, e->bmp->GetSize().height));
            break;
        }
        case Op::Text: {
            auto it = layouts_.end();
            // 句柄 → layout：textIds_ 值即 layouts_ 的键索引
            if (k.a < textKeys_.size()) it = layouts_.find(textKeys_[k.a]);
            if (it == layouts_.end()) break;
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            dc_->DrawTextLayout(D2D1::Point2F(k.f[0], k.f[1]), it->second.Get(), b,
                                D2D1_DRAW_TEXT_OPTIONS_NONE);
            break;
        }
        case Op::Line: {
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            dc_->DrawLine(D2D1::Point2F(k.f[0], k.f[1]), D2D1::Point2F(k.f[2], k.f[3]), b,
                          k.f[4] > 0.f ? k.f[4] : 1.f);
            break;
        }
        case Op::Circle: {
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            dc_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(k.f[0], k.f[1]), k.f[2], k.f[2]), b);
            break;
        }
        case Op::PushClip: {
            dc_->PushAxisAlignedClip(D2D1::RectF(k.f[0], k.f[1], k.f[0] + k.f[2], k.f[1] + k.f[3]),
                                     D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            clipKinds_.push_back(0);
            break;
        }
        case Op::PushClipRound: {
            ID2D1Geometry* geom = RoundClipGeometry(Rect(k.f[0], k.f[1], k.f[2], k.f[3]), k.f[4]);
            if (!geom) break;
            D2D1_LAYER_PARAMETERS1 params = D2D1::LayerParameters1();
            params.geometricMask = geom;
            params.maskAntialiasMode = D2D1_ANTIALIAS_MODE_PER_PRIMITIVE;
            params.maskTransform = D2D1::Matrix3x2F::Translation(k.f[0], k.f[1]);
            dc_->PushLayer(params, nullptr);
            clipKinds_.push_back(1);
            break;
        }
        case Op::PopClip: {
            if (clipKinds_.empty()) break;
            uint32_t kind = clipKinds_.back();
            clipKinds_.pop_back();
            if (kind == 0) dc_->PopAxisAlignedClip();
            else if (kind == 1) dc_->PopLayer();
            break;
        }
        case Op::PushLayer: {
            D2D1_LAYER_PARAMETERS1 params = D2D1::LayerParameters1();
            params.opacity = k.f[0];
            dc_->PushLayer(params, nullptr);
            clipKinds_.push_back(2);
            break;
        }
        case Op::PopLayer: {
            if (clipKinds_.empty()) break;
            uint32_t kind = clipKinds_.back();
            clipKinds_.pop_back();
            if (kind == 2) dc_->PopLayer();
            else if (kind == 0) dc_->PopAxisAlignedClip();
            else dc_->PopLayer();
            break;
        }
        case Op::PushTransform: {
            D2D1_MATRIX_3X2_F old = D2D1::Matrix3x2F::Identity();
            dc_->GetTransform(&old);
            xforms_.push_back(old);
            D2D1_MATRIX_3X2_F s = D2D1::Matrix3x2F::Scale(k.f[0], k.f[1], D2D1::Point2F(k.f[2], k.f[3]));
            dc_->SetTransform(s * old);
            break;
        }
        case Op::PopTransform: {
            if (xforms_.empty()) break;
            dc_->SetTransform(xforms_.back());
            xforms_.pop_back();
            break;
        }
        default:
            break;
        }
    }

    // 容错：调用方少写了 Pop，收尾补齐（先剪裁后变换，逆序弹）
    while (!clipKinds_.empty()) {
        uint32_t kind = clipKinds_.back();
        clipKinds_.pop_back();
        if (kind == 0) dc_->PopAxisAlignedClip();
        else dc_->PopLayer();
    }
    while (!xforms_.empty()) {
        dc_->SetTransform(xforms_.back());
        xforms_.pop_back();
    }
}

} // namespace xgui
