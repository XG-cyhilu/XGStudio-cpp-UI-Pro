// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 材质的渲染器侧：注册表、帧首调度、铺底。
// 具体两种材质怎么拿到输入（壁纸 / 屏幕快照）在各自目录里：
//   src/Materials/Mica/Mica.cpp
//   src/Materials/MicaAlt/MicaAlt.cpp
//   src/Materials/Acrylic/Acrylic.cpp
//
// 和 Direct2D 版最大的不同：这里不再拼效果链。
// 材质纹理里只存"糊过的底图"，去饱和、亮度归一、染色、噪点全部在像素着色器里
// 按实例参数现算——同一份烘焙结果可以喂给十种不同的 tint，也不用为每个参数组合
// 各烘一张。

#include "xgui/Renderer.h"

#include "d3d/RenderCore.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>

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
    MaterialSlot slot;
    slot.spec = spec;
    slot.dirty = true;
    materials_.push_back(std::move(slot));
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
    // 激活态只影响饱和度，着色器参数一变就有别，纹理不用重烘
    InvalidateAll();
}

void Renderer::InvalidateMaterials() {
    for (MaterialSlot& e : materials_) e.dirty = true;
    micaBaked_ = false;
    InvalidateAll();
}

void Renderer::PrepareFrameMaterials(const DrawList& list) {
    if (!core_ || materials_.empty()) return;

    bool needAcrylic = false;
    for (const Cmd& k : list.cmds) {
        if (k.op == Op::Backdrop) { needAcrylic = true; break; }
    }
    const bool needBackdrop = backdrop_ < materials_.size();
    if (!needBackdrop && !needAcrylic) return;

    // Mica 是静态图：脏了才烘，窗口缩放不重烘（贴的时候拉伸）
    if (needBackdrop) {
        MaterialSlot& e = materials_[backdrop_];
        if (e.dirty) {
            if (BakeMicaLike(e.spec)) {
                e.baked = true;
                e.dirty = false;
                e.region = ClientRect();
                micaBaked_ = true;
            } else {
                MLog(L"[material] mica bake failed id=%u", backdrop_);
            }
        }
    }

    if (!needAcrylic) return;

    // 面板底：只烘本帧真正用到的 Acrylic 规格，最多 4 种。
    // 源是 sceneSRV_，也就是"本帧开画之前"的画面，所以必须在 BeginFrame 之前。
    int budget = 4;
    for (const Cmd& k : list.cmds) {
        if (k.op != Op::Backdrop || k.a >= materials_.size() || budget <= 0) continue;
        MaterialSlot& e = materials_[k.a];
        if (e.spec.kind != MaterialKind::Acrylic) continue;
        if (BakeAcrylic(e.spec, Rect(0.f, 0.f, ClientRect().w, ClientRect().h)))
            e.baked = true, e.dirty = false, e.region = ClientRect(), --budget;
    }
}

void Renderer::DrawBackdrop(const Rect& clip) {
    if (!core_ || backdrop_ >= materials_.size()) return;
    const MaterialSlot& e = materials_[backdrop_];
    if (!e.baked) return;

    const Rect client = ClientRect();
    const MaterialSpec& s = e.spec;

    Inst it;
    it.rect[0] = 0.f;
    it.rect[1] = 0.f;
    it.rect[2] = client.w;
    it.rect[3] = client.h;
    it.uv[0] = 0.f;
    it.uv[1] = 0.f;
    it.uv[2] = 1.f;
    it.uv[3] = 1.f;
    it.prm[2] = 1.f;
    it.prm[3] = (float)kMaterial;
    it.mat[0] = Clampf(s.lumScale, 0.f, 8.f);
    it.mat[1] = Clampf(s.lumOffset, 0.f, 1.f);
    it.mat[2] = Clampf(s.tintOpacity, 0.f, 1.f);
    it.mat[3] = s.noiseOpacity;
    // 失焦就全灰：等于 Win11 的"非活动窗口去饱和"
    it.extra[3] = backdropActive_ ? Clampf(s.saturation, 0.f, 1.f) : 0.f;
    it.extra[2] = Scale();
    it.tint[0] = s.tint.r;
    it.tint[1] = s.tint.g;
    it.tint[2] = s.tint.b;
    it.tint[3] = 1.f;
    it.col[0] = it.col[1] = it.col[2] = it.col[3] = 1.f;

    core_->Push(it);
    (void)clip;
}

} // namespace xgui
