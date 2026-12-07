// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/SelectorBar.h"

#include "xgui/Theme.h"

#include "Support.h"

#include <algorithm>
#include <cmath>

namespace xgui {

namespace {
constexpr float kPillTau = 0.045f;   // 胶囊追目标的指数时间常数
constexpr float kPillH = 28.f;
constexpr float kLineH = 1.f;
} // namespace

SelectorBar::SelectorBar() : Control("selectorbar") {
    A11y().role = "tablist";
    spec_.size = 14.f;
    spec_.weight = 400;
}

void SelectorBar::AddItem(const std::wstring& text) {
    items_.push_back(text);
    Invalidate();
}

void SelectorBar::SetItems(std::vector<std::wstring> items) {
    items_ = std::move(items);
    if (selected_ >= (int)items_.size()) selected_ = (int)items_.size() - 1;
    if (selected_ < 0) selected_ = 0;
    pillInit_ = false;
    Invalidate();
}

void SelectorBar::SetSelected(int i) {
    if (items_.empty()) return;
    const int n = (int)items_.size();
    i = (std::max)(0, (std::min)(i, n - 1));
    if (i == selected_) return;
    selected_ = i;
    Invalidate();
}

void SelectorBar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    const bool dark = GetTheme() && GetTheme()->Dark();
    textColor_ = s.ColorOf("text.primary", Color::Hex(dark ? 0xFFB0B0B0 : 0xFF5C5C5C));
    textOnColor_ = s.ColorOf("accent.text", Color::Hex(dark ? 0xFF99C9F5 : 0xFF0F6CBD));
    // 深色下也是"同一条强调色的低透明度"，别拿浅色的 10% 直接翻过来用
    pillColor_ = s.ColorOf("accent.subtle", Color::Hex(dark ? 0x330F6CBD : 0x1A0F6CBD));
    hoverColor_ = s.ColorOf("surface.subtle", Color::Hex(dark ? 0xFF2E2E2E : 0xFFF5F5F5));
    lineColor_ = s.ColorOf("stroke.subtle", Color::Hex(dark ? 0xFF3A3A3A : 0xFFE0E0E0));
    disabledColor_ = s.ColorOf("text.disabled", detail::DisabledForeground(dark));
    focusRing_ = s.ColorOf("focusRing", s.ColorOf("text.primary", Color::Hex(dark ? 0xFFFFFFFF : 0xFF1B1B1F)));
    radius_ = s.Number("radius", radius_);
    spec_.size = s.Number("font.size", spec_.size);
}

Size SelectorBar::Measure(const Size& available, Renderer* renderer) {
    if (items_.empty()) return Size{ 0.f, itemH_ };

    itemW_.assign(items_.size(), 0.f);
    float maxText = 0.f;
    for (size_t i = 0; i < items_.size(); ++i) {
        float tw = 0.f;
        if (renderer) {
            const uint32_t h = renderer->AddText(items_[i], spec_, 1e6f);
            tw = renderer->TextBounds(h).w;
        }
        maxText = (std::max)(maxText, tw);
        itemW_[i] = tw + padH_ * 2.f;
    }
    if (equal_) {
        for (float& w : itemW_) w = maxText + padH_ * 2.f;
    }

    float total = 0.f;
    for (size_t i = 0; i < itemW_.size(); ++i) {
        total += itemW_[i];
        if (i + 1 < itemW_.size()) total += gap_;
    }
    const float lim = available.w > 0.f ? available.w : total;
    return Size{ (std::min)(total, lim), itemH_ };
}

void SelectorBar::Layout() {
    itemRect_.clear();
    if (items_.empty()) return;
    float x = rect_.x;
    const float y = rect_.y + (rect_.h - itemH_) * 0.5f;
    for (size_t i = 0; i < items_.size(); ++i) {
        itemRect_.push_back(Rect(x, y, itemW_[i], itemH_));
        x += itemW_[i] + gap_;
    }
}

void SelectorBar::Arrange(const Rect& r) {
    rect_ = r;
    Layout();
    // 胶囊的初值放在这里给：Paint 可能在没排过版的时候被跳过，
    // 那样第一帧读 PillRect() 会是 0,0,0,0
    if (!pillInit_ && !itemRect_.empty()) {
        const int sel = (std::max)(0, (std::min)(selected_, (int)itemRect_.size() - 1));
        const Rect& sr = itemRect_[(size_t)sel];
        pillX_ = sr.x + 2.f;
        pillW_ = (std::max)(0.f, sr.w - 4.f);
        pillInit_ = true;
    }
}

void SelectorBar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty() || items_.empty() || itemRect_.empty()) return;

    const int n = (int)items_.size();
    const int sel = (std::max)(0, (std::min)(selected_, n - 1));
    const bool dis = Disabled();
    const float hovT = HoverT();

    // 目标胶囊位置
    const Rect& sr = itemRect_[(size_t)sel];
    const float tx = sr.x + 2.f;
    const float tw = (std::max)(0.f, sr.w - 4.f);
    const float pillY = rect_.y + (rect_.h - kPillH) * 0.5f;

    if (!pillInit_) {
        pillX_ = tx;
        pillW_ = tw;
        pillInit_ = true;
    }

    for (int i = 0; i < n; ++i) {
        if (!dis && i != sel && hover_ == i && hovT > 0.01f) {
            const Rect& rc = itemRect_[(size_t)i];
            dl.FillRound(Rect(rc.x + 2.f, pillY, (std::max)(0.f, rc.w - 4.f), kPillH), radius_,
                         hoverColor_.WithAlpha(hoverColor_.a * hovT));
        }
    }

    // 胶囊（在文字下面）：禁用时压淡，别让它看着还能点
    dl.FillRound(Rect(pillX_, pillY, pillW_, kPillH), radius_,
                 dis ? pillColor_.WithAlpha(pillColor_.a * 0.4f) : pillColor_);

    // 底部一条细线，和 WinUI 一致
    dl.FillRect(Rect(rect_.x, rect_.B() - kLineH, rect_.w, kLineH), lineColor_);

    for (int i = 0; i < n; ++i) {
        const Rect& rc = itemRect_[(size_t)i];
        TextSpec sp = spec_;
        if (i == sel) sp.weight = 600;
        const uint32_t h = renderer.AddText(items_[(size_t)i], sp, (std::max)(0.f, rc.w - padH_ * 2.f));
        const Rect b = renderer.TextBounds(h);
        const Color fg = dis ? disabledColor_ : (i == sel ? textOnColor_ : textColor_);
        dl.Text(h, Rect(rc.x + padH_, rc.y + (rc.h - b.h) * 0.5f, (std::max)(0.f, rc.w - padH_ * 2.f), b.h),
                fg);
    }

    DrawFocusRing(dl, radius_, focusRing_);
}

bool SelectorBar::Tick(float dt) {
    if (items_.empty() || itemRect_.empty()) return false;
    const int n = (int)items_.size();
    const int sel = (std::max)(0, (std::min)(selected_, n - 1));
    const Rect& sr = itemRect_[(size_t)sel];
    const float tx = sr.x + 2.f;
    const float tw = (std::max)(0.f, sr.w - 4.f);

    const float dx = tx - pillX_;
    const float dw = tw - pillW_;
    if (std::fabs(dx) < 0.3f && std::fabs(dw) < 0.3f) {
        if (pillX_ != tx || pillW_ != tw) {
            pillX_ = tx;
            pillW_ = tw;
            return true;
        }
        return false;
    }
    const float k = 1.f - std::exp(-dt / kPillTau);
    pillX_ += dx * k;
    pillW_ += dw * k;
    return true;
}

void SelectorBar::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    pressed_ = -1;
    for (size_t i = 0; i < itemRect_.size(); ++i) {
        if (itemRect_[i].Contains(p)) {
            pressed_ = (int)i;
            SetStateBit(ControlState::Pressed, true);
            return;
        }
    }
}

void SelectorBar::OnPointerUp(const Point& p) {
    const int was = pressed_;
    pressed_ = -1;
    SetStateBit(ControlState::Pressed, false);
    if (was < 0 || Disabled()) return;
    if ((size_t)was < itemRect_.size() && itemRect_[(size_t)was].Contains(p) && was != selected_) {
        SetSelected(was);
        if (onSelect_) onSelect_(was);
        OnActivate();
    }
}

void SelectorBar::OnPointerMove(const Point& p) {
    int hov = -1;
    for (size_t i = 0; i < itemRect_.size(); ++i) {
        if (itemRect_[i].Contains(p)) {
            hov = (int)i;
            break;
        }
    }
    if (hov != hover_) {
        hover_ = hov;
        Invalidate();
    }
}

void SelectorBar::OnPointerLeave() {
    if (hover_ != -1 || pressed_ != -1) {
        hover_ = -1;
        pressed_ = -1;
        SetStateBit(ControlState::Pressed, false);
        Invalidate();
    }
}

} // namespace xgui
