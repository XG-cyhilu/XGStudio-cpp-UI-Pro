// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 命令执行：把 DrawList 翻译成 D2D 1.1 调用。画笔、几何全部走缓存，稳态零堆分配。

#include "xgui/Renderer.h"

#include <d2d1_1helper.h>

#include <cmath>
#include <vector>

namespace xgui {

namespace {
// 剔除阶段用的"累积变换"：平移 + 等比/异比缩放。
// 点 p 的屏幕坐标 = (sx * p.x + tx, sy * p.y + ty)。
// 旋转不参与（只影响包围盒形状，不影响量级），按恒等近似。
struct XForm {
    float tx = 0.f;
    float ty = 0.f;
    float sx = 1.f;
    float sy = 1.f;
};

// 把内容坐标的包围盒折算到当前变换下的屏幕坐标
inline Rect ApplyXForm(const Rect& r, float tx, float ty, float sx, float sy) {
    return Rect(r.x * sx + tx, r.y * sy + ty, r.w * sx, r.h * sy);
}
} // namespace

namespace {

// 描边吸到设备像素中心：奇数宽（1px）的边界落在 X.5，偶数宽落在 X.0。
// 不做这步，1 DIP 的线会跨两个像素各 50%，整条边糊成 2px 灰带。
// 描边和"底边加粗"必须用同一套吸附，否则两者会错开半像素、叠不上或叠成三层。
inline float SnapEdge(float v, float sc, bool oddPx) {
    float d = v * sc;
    return (oddPx ? (std::floor(d) + 0.5f) : std::round(d)) / sc;
}

} // namespace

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

ID2D1StrokeStyle* Renderer::RoundStroke() {
    if (!roundStroke_) {
        D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 10.f);
        d2dFactory_->CreateStrokeStyle(props, nullptr, 0, &roundStroke_);
    }
    return roundStroke_.Get();
}

ID2D1Geometry* Renderer::ArcGeometry(float radius, float fromDeg, float sweepDeg) {
    // 量化：半径 0.5 DIP、起角 2°、扫角 2°。Spinner 一帧转几度，命中率很高。
    int32_t rq = (int32_t)(Clampf(radius, 0.f, 4000.f) * 2.f + 0.5f);
    int32_t aq = (int32_t)std::lround(fromDeg / 2.f);
    int32_t sq = (int32_t)std::lround(sweepDeg / 2.f);
    uint64_t key = ((uint64_t)(uint16_t)rq << 40) | ((uint64_t)(uint16_t)(int16_t)aq << 20) |
                   (uint64_t)(uint16_t)(int16_t)sq;
    auto it = arcGeoms_.find(key);
    if (it != arcGeoms_.end()) return it->second.Get();
    if (arcGeoms_.size() > 256) arcGeoms_.clear();

    const float r = (float)rq * 0.5f;
    const float from = ((float)aq * 2.f) * 3.14159265358979f / 180.f;
    const float sweep = ((float)sq * 2.f);
    // 整圈走两个半圆，单条 arc 在 360° 时起点终点重合，D2D 会画不出来
    if (std::fabs(sweep) >= 359.f) {
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> circle;
        if (FAILED(d2dFactory_->CreatePathGeometry(&circle))) return nullptr;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> s;
        if (FAILED(circle->Open(&s))) return nullptr;
        s->BeginFigure(D2D1::Point2F(r, 0.f), D2D1_FIGURE_BEGIN_HOLLOW);
        s->AddArc(D2D1::ArcSegment(D2D1::Point2F(-r, 0.f), D2D1::SizeF(r, r), 0.f,
                                   D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        s->AddArc(D2D1::ArcSegment(D2D1::Point2F(r, 0.f), D2D1::SizeF(r, r), 0.f,
                                   D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        s->EndFigure(D2D1_FIGURE_END_OPEN);
        s->Close();
        auto& slot = arcGeoms_[key];
        slot = circle;
        return slot.Get();
    }

    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2dFactory_->CreatePathGeometry(&geo))) return nullptr;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(&sink))) return nullptr;
    const float start = from;
    const float end = from + sweep * 3.14159265358979f / 180.f;
    sink->BeginFigure(D2D1::Point2F(r * std::cos(start), r * std::sin(start)),
                      D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(D2D1::ArcSegment(
        D2D1::Point2F(r * std::cos(end), r * std::sin(end)), D2D1::SizeF(r, r), 0.f,
        sweep >= 0.f ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
        std::fabs(sweep) > 180.f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    auto& slot = arcGeoms_[key];
    slot = geo;
    return slot.Get();
}

void Renderer::PrebakeShadows(const DrawList& list, const Rect& clip) {
    // 和 ExecuteCmds 一样：命令里的坐标是"内容坐标"，滚动容器在外面套了平移，
    // 判脏区必须先把位移加回去，否则滚出首屏的卡片阴影永远不烘。
    std::vector<XForm> xf;
    float tx = 0.f, ty = 0.f;
    float sx = 1.f, sy = 1.f;
    for (size_t i = 0; i < list.cmds.size(); ++i) {
        const Cmd& k = list.cmds[i];
        switch (k.op) {
        case Op::PushTranslate:
            xf.push_back(XForm{ tx, ty, sx, sy });
            tx += k.f[0];
            ty += k.f[1];
            continue;
        case Op::PushTransform: {
            // S(s, pivot) 压在栈顶：输出坐标先缩放再平移到 pivot
            xf.push_back(XForm{ tx, ty, sx, sy });
            const float psx = k.f[0], psy = k.f[1], px = k.f[2], py = k.f[3];
            tx = psx * tx - psx * px + px;
            ty = psy * ty - psy * py + py;
            sx *= psx;
            sy *= psy;
            continue;
        }
        case Op::PushRotate:
            xf.push_back(XForm{ tx, ty, sx, sy });
            continue;
        case Op::PopTransform:
            if (!xf.empty()) {
                tx = xf.back().tx;
                ty = xf.back().ty;
                sx = xf.back().sx;
                sy = xf.back().sy;
                xf.pop_back();
            }
            continue;
        default:
            break;
        }
        if (k.op != Op::Shadow) continue;
        Rect r = ApplyXForm(Rect(k.f[0], k.f[1], k.f[2], k.f[3]), tx, ty, sx, sy);
        // 脏区外的阴影不烘：烘焙要切渲染目标 + 跑高斯模糊，一次几毫秒，
        // 宁可等它真进视口再烘
        if (!r.Inflate(32.f).Intersects(clip)) continue;
        GetShadow(k.a, k.f[4], r.w, r.h);
    }
}

void Renderer::ExecuteCmds(const DrawList& list, const Rect& clip) {
    clipKinds_.clear();

    // 脏区剔除要按"变换后"的坐标算。滚动容器会给内容套 PushTranslate，命令里
    // 存的还是内容坐标——长页面的下半截 y 上千，直接和窗口脏区比就被整段剔掉，
    // 表现为"滚到底一片空白"。这里跟着变换栈累加位移。
    std::vector<XForm> xf;
    float tx = 0.f, ty = 0.f;
    float sx = 1.f, sy = 1.f;

    for (size_t i = 0; i < list.cmds.size(); ++i) {
        const Cmd& k = list.cmds[i];
        // 裁剪栈命令必须照样执行，否则 Pop 配对乱掉；其余命令跳过一个是一个——
        // 局部刷新（悬停、按下、滚动只在内容区）时，绝大部分命令都落在脏区外面。
        switch (k.op) {
        case Op::PushTranslate:
            xf.push_back(XForm{ tx, ty, sx, sy });
            tx += k.f[0];
            ty += k.f[1];
            break;
        case Op::PushTransform: {
            xf.push_back(XForm{ tx, ty, sx, sy });
            const float psx = k.f[0], psy = k.f[1], px = k.f[2], py = k.f[3];
            tx = psx * tx - psx * px + px;
            ty = psy * ty - psy * py + py;
            sx *= psx;
            sy *= psy;
            break;
        }
        case Op::PushRotate:
            xf.push_back(XForm{ tx, ty, sx, sy });
            break;
        case Op::PopTransform:
            if (!xf.empty()) {
                tx = xf.back().tx;
                ty = xf.back().ty;
                sx = xf.back().sx;
                sy = xf.back().sy;
                xf.pop_back();
            }
            break;
        case Op::PushClip:
        case Op::PushClipRound:
        case Op::PopClip:
        case Op::PushLayer:
        case Op::PopLayer:
            break;
        default: {
            Rect bb = ApplyXForm(list.Bounds(i), tx, ty, sx, sy);
            // 阴影位图比矩形本身大一圈（模糊半径 + 位移），留够余量免得起硬边
            bb = bb.Inflate(k.op == Op::Shadow ? 32.f : 2.f);
            if (!bb.Intersects(clip)) {
                stats_.cmdsSkipped++;
                continue;
            }
            break;
        }
        }
        stats_.drawCalls++;
        switch (k.op) {
        case Op::FillRect: {
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            float x0 = k.f[0], y0 = k.f[1];
            float x1 = k.f[0] + k.f[2], y1 = k.f[1] + k.f[3];
            const float sc = Scale() > 0.f ? Scale() : 1.f;
            // 线状的填充（分隔线、进度条、底边）吸到设备像素边界。
            // 1px 的条正好跨在半像素上时会被摊成两条半透明边，看着比实际粗一档、还发灰。
            // 只碰"有一边很薄"的矩形，普通色块不做吸附，免得整体位移半像素。
            const float minSide = (std::min)(k.f[2], k.f[3]);
            if (minSide > 0.f && minSide <= 1.5f) {
                x0 = std::round(x0 * sc) / sc;
                x1 = std::round(x1 * sc) / sc;
                y0 = std::round(y0 * sc) / sc;
                y1 = std::round(y1 * sc) / sc;
                const float px = 1.f / sc;
                if (x1 - x0 < px) x1 = x0 + px;
                if (y1 - y0 < px) y1 = y0 + px;
            }
            dc_->FillRectangle(D2D1::RectF(x0, y0, x1, y1), b);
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
            auto snap = [&](float v) { return SnapEdge(v, sc, oddPx); };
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
            // 句柄 → layout：句柄是 1 起的序号，textKeys_ 是 0 起的数组
            if (k.a > 0 && k.a <= textKeys_.size()) it = layouts_.find(textKeys_[k.a - 1]);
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
            const float sw = k.f[4] > 0.f ? k.f[4] : 1.f;
            const float sc = Scale() > 0.f ? Scale() : 1.f;
            float x0 = k.f[0], y0 = k.f[1], x1 = k.f[2], y1 = k.f[3];
            // 细线吸到像素中心：chevron 折线、分隔线、图表线都是 1px，
            // 端点落在任意坐标上就会被抗锯齿摊成两像素灰带。
            // 端点都吸到 .5，横线/竖线的中心正好压在像素中心；
            // 斜线最多整体偏半像素，比糊成两像素好。
            if (sw * sc <= 1.5f) {
                x0 = SnapEdge(x0, sc, true);
                y0 = SnapEdge(y0, sc, true);
                x1 = SnapEdge(x1, sc, true);
                y1 = SnapEdge(y1, sc, true);
            }
            dc_->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), b, sw);
            break;
        }
        case Op::Underline: {
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b) break;
            float sc = Scale() > 0.f ? Scale() : 1.f;
            float w = k.f[5] > 0.f ? k.f[5] : 1.f;
            float rad = k.f[4];
            // 只让开半个圆角：让满半径的话两端各空出一截，圆角那里会露出灰色底角，
            // 看着像线没对齐。半径 2 的弧在一像素高处横向只偏零点几像素，让 1px 足够
            float inset = (std::min)(rad * 0.5f, 1.f);
            float x0 = std::round((k.f[0] + inset) * sc);
            float x1 = std::round((k.f[0] + k.f[2] - inset) * sc);
            // 起点取描边外沿：这条要整段盖住外框那一像素，只压在内侧的话
            // 外沿还是浅色，深色只剩一半，看着像两条不同颜色的线拼在一起
            bool oddPx = std::fmod(std::round(sc), 2.f) > 0.5f;
            float edge = SnapEdge(k.f[1] + k.f[3], sc, oddPx) * sc + 0.5f * sc;
            float y1 = std::round(edge);
            float y0 = std::round(edge - w * sc);
            if (x1 - x0 < 1.f || y1 - y0 < 1.f) break;
            // 关掉抗锯齿并按设备像素取整：这条线要和外侧 1px 边框严丝合缝，
            // 落在半像素上就会糊成一道 2px 淡带，比不加还难看
            D2D1_ANTIALIAS_MODE old = dc_->GetAntialiasMode();
            dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
            dc_->FillRectangle(D2D1::RectF(x0 / sc, y0 / sc, x1 / sc, y1 / sc), b);
            dc_->SetAntialiasMode(old);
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
        case Op::Arc: {
            ID2D1SolidColorBrush* b = Brush(k.color);
            if (!b || k.f[2] <= 0.f || k.f[5] <= 0.f) break;
            ID2D1Geometry* g = ArcGeometry(k.f[2], k.f[3], k.f[4]);
            if (!g) break;
            D2D1_MATRIX_3X2_F old = D2D1::Matrix3x2F::Identity();
            dc_->GetTransform(&old);
            dc_->SetTransform(D2D1::Matrix3x2F::Translation(k.f[0], k.f[1]) * old);
            dc_->DrawGeometry(g, b, k.f[5], RoundStroke());
            dc_->SetTransform(old);
            break;
        }
        case Op::Bitmap: {
            if (k.a >= images_.size() || !images_[k.a]) break;
            const Rect dest(k.f[0], k.f[1], k.f[2], k.f[3]);
            if (dest.Empty()) break;
            ID2D1Bitmap* bmp = images_[k.a].Get();
            const D2D1_SIZE_F sz = bmp->GetSize();
            // 圆角：用几何蒙版层裁一次，比圆角矩形四块拼要干净
            if (k.f[4] > 0.f) {
                ID2D1Geometry* geom = RoundClipGeometry(dest, k.f[4]);
                if (geom) {
                    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1();
                    lp.geometricMask = geom;
                    lp.maskAntialiasMode = D2D1_ANTIALIAS_MODE_PER_PRIMITIVE;
                    lp.maskTransform = D2D1::Matrix3x2F::Translation(dest.x, dest.y);
                    dc_->PushLayer(lp, nullptr);
                    dc_->DrawBitmap(bmp, dest.D2D(), 1.f, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,
                                    D2D1::RectF(0.f, 0.f, sz.width, sz.height));
                    dc_->PopLayer();
                    break;
                }
            }
            dc_->DrawBitmap(bmp, dest.D2D(), 1.f, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,
                            D2D1::RectF(0.f, 0.f, sz.width, sz.height));
            break;
        }
        case Op::Backdrop: {
            const Rect dest(k.f[0], k.f[1], k.f[2], k.f[3]);
            if (dest.Empty()) break;
            const float op = k.f[5] <= 0.f ? 1.f : Clampf(k.f[5], 0.f, 1.f);
            const MaterialSpec* spec = (k.a < materials_.size()) ? &materials_[k.a].spec : nullptr;

            bool drawn = false;
            if (spec && k.a < materials_.size() && materials_[k.a].baked && !matUnion_.Empty()) {
                // 烘焙图是按并集原点裁的，取样要减掉原点；面板超出并集时只画相交部分
                const Rect& u = matUnion_;
                const Rect hit = dest.Intersect(u);
                if (!hit.Empty()) {
                    ID2D1Bitmap* bmp = materials_[k.a].baked.Get();
                    const D2D1_RECT_F src = D2D1::RectF(hit.x - u.x, hit.y - u.y,
                                                       hit.R() - u.x, hit.B() - u.y);
                    if (k.f[4] > 0.f) {
                        ID2D1Geometry* geom = RoundClipGeometry(dest, k.f[4]);
                        if (geom) {
                            D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1();
                            lp.geometricMask = geom;
                            lp.maskAntialiasMode = D2D1_ANTIALIAS_MODE_PER_PRIMITIVE;
                            lp.maskTransform = D2D1::Matrix3x2F::Translation(dest.x, dest.y);
                            dc_->PushLayer(lp, nullptr);
                            dc_->DrawBitmap(bmp, hit.D2D(), op, D2D1_INTERPOLATION_MODE_LINEAR, src);
                            dc_->PopLayer();
                            drawn = true;
                        }
                    }
                    if (!drawn) {
                        dc_->DrawBitmap(bmp, hit.D2D(), op, D2D1_INTERPOLATION_MODE_LINEAR, src);
                        drawn = true;
                    }
                }
            }
            // 没烘出来（材质没注册、效果链建不起来、面板超出预算）：退回纯色，
            // 位置和圆角不变，不能让控件塌掉。
            if (!drawn && spec) {
                const Color fb = spec->fallback.WithAlpha(spec->fallback.a * op);
                if (k.f[4] > 0.f && spec->kind != MaterialKind::Solid) {
                    ID2D1SolidColorBrush* b = Brush(fb);
                    if (b) {
                        const float rx = (std::min)(k.f[4], dest.w * 0.5f);
                        const float ry = (std::min)(k.f[4], dest.h * 0.5f);
                        dc_->FillRoundedRectangle(D2D1::RoundedRect(dest.D2D(), rx, ry), b);
                    }
                } else {
                    ID2D1SolidColorBrush* b = Brush(fb);
                    if (b) dc_->FillRectangle(dest.D2D(), b);
                }
            }
            break;
        }
        case Op::PushTransform: {            D2D1_MATRIX_3X2_F old = D2D1::Matrix3x2F::Identity();
            dc_->GetTransform(&old);
            xforms_.push_back(old);
            D2D1_MATRIX_3X2_F s = D2D1::Matrix3x2F::Scale(k.f[0], k.f[1], D2D1::Point2F(k.f[2], k.f[3]));
            dc_->SetTransform(s * old);
            break;
        }
        case Op::PushTranslate: {
            D2D1_MATRIX_3X2_F old = D2D1::Matrix3x2F::Identity();
            dc_->GetTransform(&old);
            xforms_.push_back(old);
            D2D1_MATRIX_3X2_F t = D2D1::Matrix3x2F::Translation(k.f[0], k.f[1]);
            dc_->SetTransform(t * old);
            break;
        }
        case Op::PushRotate: {
            D2D1_MATRIX_3X2_F old = D2D1::Matrix3x2F::Identity();
            dc_->GetTransform(&old);
            xforms_.push_back(old);
            D2D1_MATRIX_3X2_F r = D2D1::Matrix3x2F::Rotation(
                k.f[0], D2D1::Point2F(k.f[1], k.f[2]));
            dc_->SetTransform(r * old);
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
