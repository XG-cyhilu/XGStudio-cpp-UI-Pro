// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 绘制命令层：控件与设计语言只往这里写命令，拿不到 ID2D1DeviceContext。
// 每条命令都是 POD，句柄指向渲染器内部的文本/阴影资源，避免每帧构造字符串。

#pragma once

#include "xgui/Types.h"

#include <cstdint>
#include <vector>

namespace xgui {

enum class Op : uint8_t {
    FillRect,
    FillRound,
    StrokeRound,
    Shadow,
    Text,
    PushClip,
    PushClipRound,
    PopClip,
    PushLayer,
    PopLayer,
    Line,
    Underline,
    Circle,
    Arc,
    Bitmap,
    PushTransform,
    PushTranslate,
    PushRotate,
    PopTransform,
    Backdrop,
};

struct Cmd {
    Op op = Op::FillRect;
    uint32_t a = 0;      // 句柄 / 半径编码 / 不透明度编码
    uint32_t b = 0;
    float f[8] = {};     // 通用浮点参数（矩形、线宽、缩放）
    Color color;
};

// 记录器。坐标系为 DIP，原点在窗口左上角。
class DrawList {
public:
    std::vector<Cmd> cmds;

    void Reset() { cmds.clear(); }

    void FillRect(const Rect& r, const Color& c) {
        Cmd k;
        k.op = Op::FillRect;
        SetRect(k, r);
        k.color = c;
        cmds.push_back(k);
    }

    void FillRound(const Rect& r, float radius, const Color& c) {
        Cmd k;
        k.op = Op::FillRound;
        SetRect(k, r);
        k.f[4] = radius;
        k.color = c;
        cmds.push_back(k);
    }

    void StrokeRound(const Rect& r, float radius, float width, const Color& c) {
        Cmd k;
        k.op = Op::StrokeRound;
        SetRect(k, r);
        k.f[4] = radius;
        k.f[5] = width;
        k.color = c;
        cmds.push_back(k);
    }

    void Shadow(const Rect& r, float radius, uint32_t spec, float scale = 1.f) {
        Cmd k;
        k.op = Op::Shadow;
        SetRect(k, r);
        k.a = spec;
        k.f[4] = radius;
        k.f[5] = scale;
        cmds.push_back(k);
    }

    void Text(uint32_t handle, const Rect& r, const Color& c) {
        Cmd k;
        k.op = Op::Text;
        SetRect(k, r);
        k.a = handle;
        k.color = c;
        cmds.push_back(k);
    }

    void Line(const Point& p0, const Point& p1, float width, const Color& c) {
        Cmd k;
        k.op = Op::Line;
        k.f[0] = p0.x; k.f[1] = p0.y; k.f[2] = p1.x; k.f[3] = p1.y; k.f[4] = width;
        k.color = c;
        cmds.push_back(k);
    }

    // 底边内侧的强调线：贴着矩形底边往上 width 的那一条，两端按 radius 内缩，
    // 渲染时按设备像素对齐（不做抗锯齿），保证是干净的 N 像素实线。
    // 用于"底边比其它三边厚一档"的按钮——外框 1px 画在像素边界上，
    // 这条线接在它内侧，两者相加正好是 2px。
    void Underline(const Rect& r, float radius, const Color& c, float width = 1.f) {
        Cmd k;
        k.op = Op::Underline;
        SetRect(k, r);
        k.f[4] = radius;
        k.f[5] = width;
        k.color = c;
        cmds.push_back(k);
    }

    void Circle(const Point& c0, float radius, const Color& c) {
        Cmd k;
        k.op = Op::Circle;
        k.f[0] = c0.x; k.f[1] = c0.y; k.f[2] = radius;
        k.color = c;
        cmds.push_back(k);
    }

    void PushClip(const Rect& r) {
        Cmd k;
        k.op = Op::PushClip;
        SetRect(k, r);
        cmds.push_back(k);
    }

    void PushClipRound(const Rect& r, float radius) {
        Cmd k;
        k.op = Op::PushClipRound;
        SetRect(k, r);
        k.f[4] = radius;
        cmds.push_back(k);
    }

    void PopClip() {
        Cmd k;
        k.op = Op::PopClip;
        cmds.push_back(k);
    }

    void PushLayer(float opacity) {
        Cmd k;
        k.op = Op::PushLayer;
        k.f[0] = Clampf(opacity, 0.f, 1.f);
        cmds.push_back(k);
    }

    void PopLayer() {
        Cmd k;
        k.op = Op::PopLayer;
        cmds.push_back(k);
    }

    // 圆弧：从 fromDeg 起顺时针扫 sweepDeg（负数反向），圆头。0° 指向正右方。
    void Arc(const Point& c, float radius, float fromDeg, float sweepDeg, float width, const Color& col) {
        Cmd k;
        k.op = Op::Arc;
        k.f[0] = c.x; k.f[1] = c.y; k.f[2] = radius;
        k.f[3] = fromDeg; k.f[4] = sweepDeg; k.f[5] = width;
        k.color = col;
        cmds.push_back(k);
    }

    // 就地缩放（绕 pivot），用于浮层"从小到大"的进场。只支持等比，够用且省事。
    void PushTransform(float sx, float sy, const Point& pivot) {
        Cmd k;
        k.op = Op::PushTransform;
        k.f[0] = sx; k.f[1] = sy; k.f[2] = pivot.x; k.f[3] = pivot.y;
        cmds.push_back(k);
    }

    // 位图：把句柄对应的整张图画进 dest。圆角靠渲染器的图层蒙版裁，
    // 不做九宫格（Image 控件自己按 Stretch 算 dest，九宫格以后再说）。
    void Bitmap(uint32_t handle, const Rect& dest, float radius = 0.f) {
        Cmd k;
        k.op = Op::Bitmap;
        SetRect(k, dest);
        k.a = handle;
        k.f[4] = radius;
        cmds.push_back(k);
    }

    // 整体平移。浮层"滑出来"用：内容一起挪，不是从一边长出来那种。
    void PushTranslate(float dx, float dy) {
        Cmd k;
        k.op = Op::PushTranslate;
        k.f[0] = dx; k.f[1] = dy;
        cmds.push_back(k);
    }

    // 绕 pivot 旋转（角度制，顺时针为正）。下拉箭头翻转、旋转指示器用。
    void PushRotate(float deg, const Point& pivot) {
        Cmd k;
        k.op = Op::PushRotate;
        k.f[0] = deg; k.f[1] = pivot.x; k.f[2] = pivot.y;
        cmds.push_back(k);
    }

    void PopTransform() {
        Cmd k;
        k.op = Op::PopTransform;
        cmds.push_back(k);
    }

    // 材质底：把注册过的 Acrylic 材质铺满 rect，圆角由渲染器裁。
    // 命令执行时取的画面是"本帧开始之前"的内容，所以它必须先于控件自身内容出现，
    // 和画底色一个道理。Mica 是窗口基础层，不走这条命令。
    void Backdrop(const Rect& r, float radius, uint32_t material, float opacity = 1.f) {
        Cmd k;
        k.op = Op::Backdrop;
        SetRect(k, r);
        k.a = material;
        k.f[4] = radius;
        k.f[5] = opacity;
        cmds.push_back(k);
    }

    // 命令包围盒（忽略裁剪，用于脏区求交的快速剔除）
    Rect Bounds(size_t index) const {
        const Cmd& k = cmds[index];
        if (k.op == Op::PopClip || k.op == Op::PopLayer || k.op == Op::PushTransform ||
            k.op == Op::PushRotate || k.op == Op::PopTransform)
            return Rect();
        if (k.op == Op::Line) {
            return Rect::LTRB((std::min)(k.f[0], k.f[2]), (std::min)(k.f[1], k.f[3]),
                              (std::max)(k.f[0], k.f[2]), (std::max)(k.f[1], k.f[3]))
                   .Inflate(k.f[4]);
        }
        if (k.op == Op::Circle) {
            float r = k.f[2] * 2.f;
            return Rect(k.f[0] - k.f[2], k.f[1] - k.f[2], r, r);
        }
        if (k.op == Op::Arc) {
            float pad = k.f[2] + k.f[5];
            return Rect(k.f[0] - pad, k.f[1] - pad, pad * 2.f, pad * 2.f);
        }
        if (k.op == Op::Bitmap) return Rect(k.f[0], k.f[1], k.f[2], k.f[3]);
        return Rect(k.f[0], k.f[1], k.f[2], k.f[3]);
    }

private:
    static void SetRect(Cmd& k, const Rect& r) {
        k.f[0] = r.x; k.f[1] = r.y; k.f[2] = r.w; k.f[3] = r.h;
    }
};

} // namespace xgui
