// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/StackPanel.h"

#include "xgui/Renderer.h"

#include <algorithm>

namespace xgui {

StackPanel::StackPanel() : Panel("stackpanel") {}

Size StackPanel::ChildMeasureAxis(Control* c, const Size& inner, Renderer* renderer) {
    if (!c) return Size{};
    // 垂直排布：宽度受可用宽约束，高度不受限（内容多高就多高）
    // 水平排布：反过来。这里给 1e6 而不是 inner 的对应值，否则子控件会被压扁。
    const Size avail = orient_ == Orientation::Vertical ? Size{ inner.w, 1e6f }
                                                        : Size{ 1e6f, inner.h };
    return ChildMeasure(c, avail, renderer);
}

Size StackPanel::MeasureCore(const Size& available, Renderer* renderer) {
    float main = 0.f;   // 主轴累计
    float cross = 0.f;  // 交叉轴最大值
    int n = 0;
    for (Control* c : Children()) {
        const Size s = ChildMeasureAxis(c, available, renderer);
        const auto fit = fixedMain_.find(c);
        const bool fixed = fit != fixedMain_.end();
        if (orient_ == Orientation::Vertical) {
            main += fixed ? fit->second : (std::max)(0.f, s.h);
            cross = (std::max)(cross, s.w);
        } else {
            main += fixed ? fit->second : (std::max)(0.f, s.w);
            cross = (std::max)(cross, s.h);
        }
        ++n;
    }
    if (n > 1) main += gap_ * (float)(n - 1);

    if (orient_ == Orientation::Vertical) {
        // 垂直：宽度撑满可用宽（列表项都是整行），高度按内容。
        // "可用宽"是 1e6 的时候（Grid / Viewbox 量内容的第一遍）不能原样还回去，
        // 那不是"撑满"而是"内容有一百万宽"，整块会被撑爆、缩放算出来是 0。
        const bool unbounded = available.w >= 1e5f;
        const float w = (!unbounded && available.w > 0.f) ? available.w : cross;
        return Size{ w, main };
    }
    // 水平：宽度按内容，高度也按内容。绝不能把 available.h（调用方通常给 1e6）
    // 原样还回去，否则父容器会以为这一行有无限高，整块被撑爆。
    return Size{ main, cross };
}

void StackPanel::ArrangeCore(const Rect& inner) {
    const Size avail{ inner.w, inner.h };
    float mainPos = orient_ == Orientation::Vertical ? inner.y : inner.x;
    for (Control* c : Children()) {
        const Size s = ChildMeasureAxis(c, avail, nullptr);
        const auto fit = fixedMain_.find(c);
        if (orient_ == Orientation::Vertical) {
            const float h = fit != fixedMain_.end() ? fit->second : (std::max)(0.f, s.h);
            c->Arrange(Rect(inner.x, mainPos, inner.w, h));
            mainPos += h + gap_;
        } else {
            const float w = fit != fixedMain_.end() ? fit->second : (std::max)(0.f, s.w);
            // 交叉轴不硬撑：行高由最高的子控件决定，矮的（分隔线）自己居中或贴顶
            const float ch = (std::min)((std::max)(s.h, 0.f), inner.h);
            const float cy = crossCenter_.count(c) ? inner.y + (inner.h - ch) * 0.5f : inner.y;
            c->Arrange(Rect(mainPos, cy, w, ch));
            mainPos += w + gap_;
        }
    }
}

void StackPanel::PaintCore(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)renderer;
    if (!card_) return;
    dl.FillRound(rect_, radius_,
                 style.ColorOf("surface.overlay", Color::Hex(0xFFFFFFFF)));
    dl.StrokeRound(rect_, radius_, 1.f,
                   style.ColorOf("stroke.subtle", Color::Hex(0xFFE0E0E0)));
}

} // namespace xgui
