// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 材质的渲染器侧：注册表、效果链组装、帧首调度、铺底。
// 具体两种材质怎么拿到输入（壁纸 / 屏幕快照）在各自目录里：
//   src/Materials/Mica/Mica.cpp
//   src/Materials/MicaAlt/MicaAlt.cpp
//   src/Materials/Acrylic/Acrylic.cpp

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>
#include <d2d1effects.h>      // CLSID_D2D1CrossFade
#include <d2d1effects_2.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <random>
#include <vector>

namespace xgui {

// 材质烘焙的失败一律安静（画面退化成纯色），所以原因必须落盘
static void MLog(const wchar_t* fmt, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    vswprintf_s(buf, fmt, ap);
    va_end(ap);
    FILE* f = _wfopen(L"xgui.log", L"a, ccs=UTF-8");
    if (f) { fwprintf(f, L"%s\n", buf); fclose(f); }
}

uint32_t Renderer::AddMaterial(const MaterialSpec& spec) {
    const uint32_t key = MaterialKeyHash(spec);
    auto it = materialKeys_.find(key);
    if (it != materialKeys_.end()) return it->second;

    uint32_t id = (uint32_t)materials_.size();
    MaterialEntry e;
    e.spec = spec;
    materials_.push_back(std::move(e));
    materialKeys_[key] = id;
    return id;
}

const MaterialSpec* Renderer::MaterialOf(uint32_t id) const {
    if (id >= materials_.size()) return nullptr;
    return &materials_[id].spec;
}

void Renderer::SetBackdrop(uint32_t material) {
    if (backdrop_ == material) return;
    backdrop_ = material;
    InvalidateAll();   // 换底要整窗重铺
}

void Renderer::SetBackdropActive(bool active) {
    if (backdropActive_ == active) return;
    backdropActive_ = active;
    if (backdrop_ < materials_.size()) materials_[backdrop_].dirty = true;
    InvalidateAll();
}

void Renderer::InvalidateMaterials() {
    for (MaterialEntry& e : materials_) e.dirty = true;
    InvalidateAll();
}

bool Renderer::BuildMaterialEffects(MaterialEntry& e) {
    if (e.tintFade) return true;
    if (!dc_) return false;

    auto make = [this](const IID& clsid, Microsoft::WRL::ComPtr<ID2D1Effect>& out) {
        if (FAILED(dc_->CreateEffect(clsid, &out)) || !out) return false;
        return true;
    };
    if (!make(CLSID_D2D1BitmapSource, e.srcFx)) return false;
    if (!make(CLSID_D2D1GaussianBlur, e.blurFx)) return false;
    if (!make(CLSID_D2D1Flood, e.floodTint)) return false;
    if (!make(CLSID_D2D1CrossFade, e.tintFade)) return false;
    if (!make(CLSID_D2D1Saturation, e.satFx)) return false;
    if (!make(CLSID_D2D1ColorMatrix, e.lumFx)) return false;

    const MaterialSpec& s = e.spec;

    // 亮度归一：out = in * lumScale + lumOffset。先把糊过的壁纸的明暗压平
    // （乘以小于 1 的系数），再整体抬到主题色的亮度上，这样它才和 tint 同量级，
    // 后面按权重淡入时不会把整窗拖暗。alpha 保持 1。
    {
        const float k = Clampf(s.lumScale, 0.f, 8.f);
        const float o = Clampf(s.lumOffset, 0.f, 1.f);
        D2D1_MATRIX_5X4_F m = D2D1::Matrix5x4F(k, 0.f, 0.f, 0.f,
                                              0.f, k, 0.f, 0.f,
                                              0.f, 0.f, k, 0.f,
                                              0.f, 0.f, 0.f, 1.f,
                                              o, o, o, 0.f);
        e.lumFx->SetValue(D2D1_COLORMATRIX_PROP_COLOR_MATRIX, m);
        e.lumFx->SetInputEffect(0, e.blurFx.Get());
    }

    // 模糊：边缘硬截断，质量让位给速度（素材本来就是低频的）
    e.blurFx->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD);
    e.blurFx->SetValue(D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION, D2D1_DIRECTIONALBLUR_OPTIMIZATION_SPEED);
    e.blurFx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,
                       (std::max)(0.01f, s.blurSigma));

    // 染色：flood 给不透明纯色，权重交给 CrossFade 做线性插值。
    // 不用 Blend 系的 LUMINOSITY / COLOR：两者都不吃输入 alpha，而且 LUMINOSITY 会把
    // 深色高饱和壁纸"提亮后 clip"成一块块发光的脏色，正是之前 Mica 不像 Mica 的原因。
    // "按比例往 tint 色淡入"既压平了明暗，也把壁纸的色度按 (1 - tintOpacity) 收掉了。
    //
    // 注意 CrossFade 的 WEIGHT 实测是**第一个输入**的权重（与 MSDN 描述的相反，
    // 一次 0.85 的实验直接把整窗画成了壁纸本身）。所以输入 0 放 tint，
    // 权重直接就是 tintOpacity：0 = 全壁纸，1 = 纯 tint。
    e.floodTint->SetValue(D2D1_FLOOD_PROP_COLOR, s.tint.WithAlpha(1.f).D2D());
    e.tintFade->SetValue(D2D1_CROSSFADE_PROP_WEIGHT, Clampf(s.tintOpacity, 0.f, 1.f));
    e.tintFade->SetInputEffect(0, e.floodTint.Get());
    e.tintFade->SetInputEffect(1, e.lumFx.Get());

    // 两种材质的输入不一样：
    //   Mica   壁纸 -> [去饱和] -> blur
    //   Acrylic 每帧快照直接喂 blur
    // 注意不能拿 Flood 垫底再 Composite：Flood 的输出是无限大，Composite 的
    // 输出范围跟着变成无限，模糊就会以「图表配置错误」直接失败。
    // 不透明底改由烘焙时先 Clear(fallback) 解决。
    if (s.kind == MaterialKind::Mica || s.kind == MaterialKind::MicaAlt) {
        e.satFx->SetValue(D2D1_SATURATION_PROP_SATURATION, 1.f);
        e.satFx->SetInputEffect(0, e.srcFx.Get());
        e.blurFx->SetInputEffect(0, e.satFx.Get());
    } else {
        e.blurFx->SetInput(0, nullptr);
    }

    materialsReady_ = true;
    return true;
}

bool Renderer::BakeMaterial(uint32_t id) {
    if (id >= materials_.size()) return false;
    MaterialEntry& e = materials_[id];
    if (e.spec.kind == MaterialKind::Solid) { e.dirty = false; return false; }
    if (!BuildMaterialEffects(e)) return false;

    bool ok = false;
    switch (e.spec.kind) {
    case MaterialKind::Mica:
    case MaterialKind::MicaAlt:
        ok = BakeMicaLike(e);
        break;
    case MaterialKind::Acrylic:
        ok = BakeAcrylic(e);
        break;
    default:
        break;
    }
    e.dirty = !ok;
    return ok;
}

ID2D1BitmapBrush* Renderer::NoiseBrush() {
    if (noiseBrush_) return noiseBrush_.Get();
    if (!dc_) return nullptr;

    // Fluent 的颗粒是 1:1 的细噪点，平铺才不变形。128 足够，再大只是浪费显存。
    const int kSide = 128;
    std::vector<uint32_t> px((size_t)kSide * kSide);
    std::mt19937 rng(0x9E3779B9u);
    for (uint32_t& v : px) {
        const uint32_t n = rng() & 0xFFu;
        v = 0xFF000000u | (n << 16) | (n << 8) | n;
    }
    D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
    Microsoft::WRL::ComPtr<ID2D1Bitmap> bmp;
    if (FAILED(dc_->CreateBitmap(D2D1::SizeU(kSide, kSide), px.data(), kSide * 4, &bp, &bmp)))
        return nullptr;
    noiseBmp_ = bmp;

    D2D1_BITMAP_BRUSH_PROPERTIES props = D2D1::BitmapBrushProperties(
        D2D1_EXTEND_MODE_WRAP, D2D1_EXTEND_MODE_WRAP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    if (FAILED(dc_->CreateBitmapBrush(noiseBmp_.Get(), props, &noiseBrush_))) return nullptr;
    return noiseBrush_.Get();
}

ID2D1Bitmap* Renderer::SnapshotScene(const Rect& dipRect) {
    if (!scene_ || !dc_) return nullptr;

    const float scale = Scale() > 0.f ? Scale() : 1.f;
    int l = (int)std::floor(dipRect.x * scale);
    int t = (int)std::floor(dipRect.y * scale);
    int r = (int)std::ceil(dipRect.R() * scale);
    int b = (int)std::ceil(dipRect.B() * scale);
    l = (int)Clampf((float)l, 0.f, (float)pxW_);
    t = (int)Clampf((float)t, 0.f, (float)pxH_);
    r = (int)Clampf((float)r, 0.f, (float)pxW_);
    b = (int)Clampf((float)b, 0.f, (float)pxH_);
    const int w = r - l, h = b - t;
    if (w <= 0 || h <= 0) return nullptr;

    // 快照本身就是一张 D2D 位图，用 CopyFromBitmap 从场景拷。两个坑：
    //   1) 不能用"D3D 纹理 + CreateBitmapFromDxgiSurface"——那种位图喂给效果会
    //      以「图表配置错误」(0x8899001E) 失败，实测不能当 GaussianBlur 的输入。
    //   2) 选项用 NONE，不能用 CANNOT_DRAW（这台机器上 CreateBitmap 直接失败）。
    if (!snapBmp_ || snapW_ != w || snapH_ != h) {
        snapBmp_.Reset();
        D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            dpi_, dpi_);
        if (FAILED(dc_->CreateBitmap(D2D1::SizeU((UINT)w, (UINT)h), nullptr, 0, &props, &snapBmp_))) {
            MLog(L"[material] snapshot CreateBitmap failed %dx%d dpi=%.1f", w, h, dpi_);
            return nullptr;
        }
        snapW_ = w;
        snapH_ = h;
    }

    const D2D1_POINT_2U dst = D2D1::Point2U(0, 0);
    const D2D1_RECT_U src = D2D1::RectU((UINT32)l, (UINT32)t, (UINT32)r, (UINT32)b);
    const HRESULT hr = snapBmp_->CopyFromBitmap(&dst, scene_.Get(), &src);
    if (FAILED(hr)) {
        MLog(L"[material] snapshot CopyFromBitmap hr=0x%08X %d,%d-%d,%d", (unsigned)hr, l, t, r, b);
        return nullptr;
    }
    return snapBmp_.Get();
}

void Renderer::PrepareFrameMaterials(const DrawList& list) {
    if (materials_.empty()) return;
    if (!materialsReady_ && !dc_) return;

    bool needAcrylic = false;
    for (const Cmd& k : list.cmds) {
        if (k.op == Op::Backdrop) { needAcrylic = true; break; }
    }
    const bool needBackdrop = backdrop_ < materials_.size();
    if (!needBackdrop && !needAcrylic) return;

    // Mica 是静态图：只有脏了才烘，窗口缩放都不烘（绘制时拉伸）
    if (needBackdrop) {
        MaterialEntry& e = materials_[backdrop_];
        if (e.dirty) BakeMaterial(backdrop_);
    }

    if (!needAcrylic) return;

    // 只取面板的并集去拷贝和模糊：面板小的时候成本跟着小，
    // 全窗糊一次在 4K 上是要还债的。
    Rect uni;
    float pad = 0.f;
    for (const Cmd& k : list.cmds) {
        if (k.op != Op::Backdrop) continue;
        Rect r(k.f[0], k.f[1], k.f[2], k.f[3]);
        uni = uni.Union(r);
        if (k.a < materials_.size())
            pad = (std::max)(pad, materials_[k.a].spec.blurSigma * 3.f);  // 模糊半径外沿
    }
    if (uni.Empty()) return;
    // 拷贝范围要含糊出去的那一圈，否则边缘会把外面的透明拉进来发黑
    Rect snapRect = uni.Inflate(std::ceil(pad) + 1.f).Intersect(ClientRect());
    if (snapRect.Empty()) return;
    matUnion_ = snapRect;

    ID2D1Bitmap* snap = SnapshotScene(snapRect);
    if (!snap) return;

    // 同一帧里多个不同 tint 的面板各自烘一次；超过 4 个说明用法不对，
    // 剩下的直接走纯色，免得一帧切十几次渲染目标。
    int budget = 4;
    for (const Cmd& k : list.cmds) {
        if (k.op != Op::Backdrop) continue;
        if (k.a >= materials_.size() || budget <= 0) continue;
        MaterialEntry& e = materials_[k.a];
        if (e.spec.kind != MaterialKind::Acrylic) continue;
        if (BakeMaterial(k.a)) --budget;
    }
}

void Renderer::DrawBackdrop(const Rect& clip) {
    if (backdrop_ >= materials_.size()) return;
    MaterialEntry& e = materials_[backdrop_];
    if (!e.baked) return;

    // 壁纸图整张拉伸铺满客户区：Mica 糊过，看不出比例失真。
    // 用 DrawBitmap 的 (dest, src) 重载——DrawImage 那个是把 rect 当"源区域"的，
    // 传客户区进去只会得到 1:1 的一小块。
    const Rect client = ClientRect();
    const D2D1_SIZE_F sz = e.baked->GetSize();
    dc_->DrawBitmap(e.baked.Get(), client.D2D(), 1.f, D2D1_INTERPOLATION_MODE_LINEAR,
                    D2D1::RectF(0.f, 0.f, sz.width, sz.height));

    // 颗粒必须在最终分辨率上铺：烘进 640 宽的缩略图再拉伸，一颗噪声会变成 1.7 颗大点。
    // 这是 Mica 唯一的逐像素开销，WRAP 平铺、DIP 1:1。
    if (e.spec.noiseOpacity > 0.f) {
        if (ID2D1BitmapBrush* nb = NoiseBrush()) {
            nb->SetOpacity(e.spec.noiseOpacity);
            nb->SetTransform(D2D1::Matrix3x2F::Identity());
            dc_->FillRectangle(clip.D2D(), nb);
        }
    }
}

} // namespace xgui
