// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/BreadcrumbBar.h"

#include "xgui/Theme.h"

#include "Support.h"

#include <algorithm>
#include <cmath>

namespace xgui {

namespace {
constexpr float kSepW = 16.f;   // 分隔符占位
constexpr const wchar_t* kSep = L"\u203A";   // ›
} // namespace

BreadcrumbBar::BreadcrumbBar() : Control("breadcrumbbar") {
    A11y().role = "navigation";
    itemSpec_.size = 14.f;
    itemSpec_.weight = 400;
    lastSpec_.size = 14.f;
    lastSpec_.weight = 600;
    sepSpec_.size = 13.f;
    sepSpec_.weight = 400;
}

void BreadcrumbBar::SetItems(std::vector<std::wstring> items) {
    items_ = std::move(items);
    hover_ = -1;
    pressed_ = -1;
    Invalidate();
}

void BreadcrumbBar::AddItem(const std::wstring& t) {
    items_.push_back(t);
    Invalidate();
}

void BreadcrumbBar::Clear() {
    items_.clear();
    itemRect_.clear();
    itemIndex_.clear();
    hover_ = -1;
    pressed_ = -1;
    Invalidate();
}

void BreadcrumbBar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    const bool dark = GetTheme() && GetTheme()->Dark();
    textColor_ = s.ColorOf("text.primary", Color::Hex(dark ? 0xFFFFFFFF : 0xFF1B1B1F));
    dimColor_ = s.ColorOf("text.secondary", Color::Hex(dark ? 0xFFB0B0B0 : 0xFF5C5C5C));
    hoverColor_ = s.ColorOf("surface.subtle", Color::Hex(dark ? 0xFF323232 : 0xFFF5F5F5));
    sepColor_ = s.ColorOf("text.secondary", Color::Hex(dark ? 0xFF9A9A9A : 0xFF616161));
    disabledColor_ = s.ColorOf("text.disabled", detail::DisabledForeground(dark));
    focusRing_ = s.ColorOf("focusRing", s.ColorOf("text.primary", Color::Hex(dark ? 0xFFFFFFFF : 0xFF1B1B1F)));
    itemSpec_.size = s.Number("font.size", itemSpec_.size);
    lastSpec_.size = itemSpec_.size;
    sepSpec_.size = itemSpec_.size - 1.f;
}

Size BreadcrumbBar::Measure(const Size& available, Renderer* renderer) {
    itemW_.assign(items_.size(), 0.f);
    totalW_ = 0.f;
    if (items_.empty()) return Size{ 0.f, itemH_ };

    for (size_t i = 0; i < items_.size(); ++i) {
        float tw = 0.f;
        if (renderer) {
            const uint32_t h = renderer->AddText(items_[i], i + 1 == items_.size() ? lastSpec_ : itemSpec_);
            tw = renderer->TextBounds(h).w;
        }
        itemW_[i] = tw + padH_ * 2.f;
    }
    for (size_t i = 0; i < items_.size(); ++i) {
        totalW_ += itemW_[i];
        if (i + 1 < items_.size()) totalW_ += kSepW;
    }

    const float lim = available.w > 0.f ? available.w : totalW_;
    return Size{ (std::min)(totalW_, lim), itemH_ };
}

void BreadcrumbBar::Layout(float x, float availW) {
    itemRect_.clear();
    itemIndex_.clear();
    dotsRect_ = Rect();
    folded_ = false;
    headCount_ = 0;
    if (items_.empty()) return;

    const float cy = rect_.y + (rect_.h - itemH_) * 0.5f;
    const int n = (int)items_.size();

    if (totalW_ <= availW + 0.5f) {
        float cx = x;
        for (int i = 0; i < n; ++i) {
            itemRect_.push_back(Rect(cx, cy, itemW_[(size_t)i], itemH_));
            itemIndex_.push_back(i);
            cx += itemW_[(size_t)i];
            if (i + 1 < n) cx += kSepW;
        }
        return;
    }

    // 折叠：首项是"我从哪来"的锚，先给它留位置，再拿剩下的填尾巴。
    // 末项永远留，实在放不下就截宽，绝不越界。
    folded_ = true;
    float cx = x;
    float room = availW;
    const float headNeed = n >= 2 ? itemW_[0] + kSepW : 0.f;
    const bool keepHead = headNeed > 0.f && headNeed + dotsW_ + kSepW <= availW;
    if (keepHead) room -= headNeed + dotsW_ + kSepW;
    else room -= dotsW_ + kSepW;

    std::vector<int> tail;
    float tailW = 0.f;
    for (int i = n - 1; i >= 1; --i) {
        const float add = itemW_[(size_t)i] + (tail.empty() ? 0.f : kSepW);
        if (!tail.empty() && tailW + add > room) break;
        tail.push_back(i);
        tailW += add;
    }
    std::reverse(tail.begin(), tail.end());

    if (keepHead) {
        itemRect_.push_back(Rect(cx, cy, itemW_[0], itemH_));
        itemIndex_.push_back(0);
        headCount_ = 1;
        cx += headNeed;
    }
    dotsRect_ = Rect(cx, cy, dotsW_, itemH_);
    cx += dotsW_ + kSepW;

    for (size_t k = 0; k < tail.size(); ++k) {
        const int i = tail[k];
        itemRect_.push_back(Rect(cx, cy, itemW_[(size_t)i], itemH_));
        itemIndex_.push_back(i);
        cx += itemW_[(size_t)i] + kSepW;
    }

    // 一律收进可用宽：宁可让最后一项被省略号截，也不甩到容器外面
    for (Rect& r : itemRect_) {
        if (r.x + r.w > x + availW) r.w = (std::max)(0.f, x + availW - r.x);
    }
}

void BreadcrumbBar::Arrange(const Rect& r) {
    rect_ = r;
    Layout(r.x, r.w);
}

void BreadcrumbBar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty() || items_.empty()) return;

    const bool dis = Disabled();
    // 悬停底跟着鼠标进出的连续量淡入淡出，切项时才是硬切（项与项之间本来就该立刻跟手）
    const float hovT = HoverT();
    const int n = (int)items_.size();
    for (size_t k = 0; k < itemRect_.size(); ++k) {
        const int i = itemIndex_[k];
        const Rect& rc = itemRect_[k];
        const bool last = (i + 1 == n);

        if (!dis && !last && hover_ == i && hovT > 0.01f) {
            dl.FillRound(rc, 4.f, hoverColor_.WithAlpha(hoverColor_.a * hovT));
        }
        const TextSpec& sp = last ? lastSpec_ : itemSpec_;
        const uint32_t h = renderer.AddText(items_[(size_t)i], sp, rc.w - padH_ * 2.f);
        const Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(rc.x + padH_, rc.y + (rc.h - b.h) * 0.5f, rc.w - padH_ * 2.f, b.h),
                dis ? disabledColor_ : (last ? textColor_ : dimColor_));

        // 分隔符画在"这一项右边、下一项左边"的缝里
        if (k + 1 < itemRect_.size()) {
            const float sx = rc.R() + kSepW * 0.5f;
            const uint32_t sh = renderer.AddText(kSep, sepSpec_, kSepW);
            const Rect sb = renderer.TextBounds(sh);
            dl.Text(sh, Rect(sx - kSepW * 0.5f, rc.y + (rc.h - sb.h) * 0.5f, kSepW, sb.h),
                    dis ? disabledColor_ : sepColor_);
        }
    }

    if (folded_ && !dotsRect_.Empty()) {
        // 省略号后面还跟着项时才补分隔符，否则和后面的项连成一片
        if ((int)itemRect_.size() > headCount_) {
            const float sx = dotsRect_.R() + kSepW * 0.5f;
            const uint32_t sh = renderer.AddText(kSep, sepSpec_, kSepW);
            const Rect sb = renderer.TextBounds(sh);
            dl.Text(sh, Rect(sx - kSepW * 0.5f, dotsRect_.y + (dotsRect_.h - sb.h) * 0.5f, kSepW, sb.h),
                    dis ? disabledColor_ : sepColor_);
        }
        const uint32_t h = renderer.AddText(L"\u2026", itemSpec_, dotsRect_.w);
        const Rect b = renderer.TextBounds(h);
        // 省略号按格居中，不然会贴在左边
        dl.Text(h, Rect(dotsRect_.x + (dotsRect_.w - b.w) * 0.5f,
                        dotsRect_.y + (dotsRect_.h - b.h) * 0.5f, b.w, b.h),
                dis ? disabledColor_ : dimColor_);
    }

    DrawFocusRing(dl, 4.f, focusRing_);
}

void BreadcrumbBar::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    pressed_ = -1;
    const int n = (int)items_.size();
    for (size_t k = 0; k < itemRect_.size(); ++k) {
        if (itemRect_[k].Contains(p) && itemIndex_[k] + 1 != n) {
            pressed_ = itemIndex_[k];
            SetStateBit(ControlState::Pressed, true);
            return;
        }
    }
}

void BreadcrumbBar::OnPointerUp(const Point& p) {
    const int was = pressed_;
    pressed_ = -1;
    SetStateBit(ControlState::Pressed, false);
    if (was < 0 || Disabled()) return;
    for (size_t k = 0; k < itemRect_.size(); ++k) {
        if (itemRect_[k].Contains(p) && itemIndex_[k] == was) {
            if (onClick_) onClick_(was);
            OnActivate();
            break;
        }
    }
}

void BreadcrumbBar::OnPointerMove(const Point& p) {
    int hov = -1;
    const int n = (int)items_.size();
    if (!Disabled()) {
        for (size_t k = 0; k < itemRect_.size(); ++k) {
            if (itemRect_[k].Contains(p) && itemIndex_[k] + 1 != n) {
                hov = itemIndex_[k];
                break;
            }
        }
    }
    if (hov != hover_) {
        hover_ = hov;
        Invalidate();
    }
}

void BreadcrumbBar::OnPointerLeave() {
    if (hover_ != -1 || pressed_ != -1) {
        hover_ = -1;
        pressed_ = -1;
        SetStateBit(ControlState::Pressed, false);
        Invalidate();
    }
}

} // namespace xgui
