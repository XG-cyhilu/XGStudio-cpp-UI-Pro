// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/CommandBarFlyout.h"

#include "xgui/Shapes.h"
#include "xgui/components/AppBar.h"
#include "xgui/components/Menu.h"

#include "Support.h"

#include <algorithm>

namespace xgui {

CommandBarFlyout::CommandBarFlyout() : Panel("commandbar") {
    A11y().role = "commandbar";
    SetPadding(Insets(4.f));
    SetCard(true, 8.f);
}

CommandBarFlyout::~CommandBarFlyout() {
    if (menu_) {
        menu_->SetOnClosed(nullptr);
        menu_->Close();
        menu_.reset();
    }
}

int CommandBarFlyout::AddCommand(std::wstring label, uint32_t glyph, std::function<void()> cb) {
    Cmd c;
    c.label = label;
    c.glyph = glyph;
    c.cb = std::move(cb);

    auto* b = new AppBarButton();
    b->SetCompact(true);
    b->SetGlyph(glyph);
    b->SetLabel(label);
    const int idx = (int)cmds_.size();
    b->SetOnPress([this, idx] { Invoke(idx); });

    cmds_.push_back(std::move(c));
    buttons_.push_back(b);
    AddChild(b);
    Invalidate();
    return idx;
}

void CommandBarFlyout::ClearCommands() {
    if (menu_) {
        menu_->Close();
        menu_.reset();
    }
    buttons_.clear();
    cmds_.clear();
    ClearChildren();
    hidden_ = 0;
    overflowRect_ = Rect();
    Invalidate();
}

void CommandBarFlyout::Invoke(int i) {
    if (i < 0 || i >= (int)cmds_.size()) return;
    if (cmds_[(size_t)i].cb) cmds_[(size_t)i].cb();
}

void CommandBarFlyout::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    overHover_ = s.ColorOf("appbar.bg.hover", Color::Hex(0x0F000000));
    overPress_ = s.ColorOf("appbar.bg.pressed", Color::Hex(0x14000000));
    overFg_ = s.ColorOf("appbar.fg", Color::Hex(0xFF1B1B1B));
    btn_ = s.Number("commandbar.button.size", btn_);
    gap_ = s.Number("commandbar.gap", gap_);
    overW_ = s.Number("commandbar.overflow.width", overW_);
}

Size CommandBarFlyout::Measure(const Size& available, Renderer* renderer) {
    return Panel::Measure(available, renderer);
}

Size CommandBarFlyout::MeasureCore(const Size& available, Renderer* renderer) {
    float w = 0.f;
    for (Control* c : buttons_) {
        ChildMeasure(c, Size{ btn_, btn_ }, renderer);
        w += btn_ + gap_;
    }
    if (!buttons_.empty()) w -= gap_;
    if (!buttons_.empty()) w += overW_ * 0.f;   // 溢出键只在排不下时才占位

    const float h = btn_;
    return Size{ available.w > 0.f ? (std::min)(w > 0.f ? w : btn_, available.w) : w,
                 available.h > 0.f ? (std::min)(h, available.h) : h };
}

void CommandBarFlyout::ArrangeCore(const Rect& inner) {
    for (Control* c : buttons_) c->Arrange(Rect());

    const int n = (int)buttons_.size();
    int fit = n;
    if (overflow_ && n > 0) {
        const float need = (float)n * btn_ + (float)(n - 1) * gap_;
        if (need > inner.w) {
            const float room = inner.w - overW_ - gap_;
            fit = room > 0.f ? (int)((room + gap_) / (btn_ + gap_)) : 0;
            fit = (int)Clampf((float)fit, 0.f, (float)n);
        }
    }
    hidden_ = n - fit;

    const float y = inner.y + (inner.h - btn_) * 0.5f;
    float x = inner.x;
    for (int i = 0; i < fit; ++i) {
        buttons_[(size_t)i]->Arrange(Rect(x, y, btn_, btn_));
        x += btn_ + gap_;
    }

    overflowRect_ = hidden_ > 0 ? Rect(x, y, overW_, btn_) : Rect();
}

void CommandBarFlyout::OpenOverflow() {
    if (hidden_ <= 0) return;
    if (menu_) {
        menu_->SetOnClosed(nullptr);
        menu_->Close();
        menu_.reset();
    }
    menu_ = std::make_unique<Menu>();
    int firstHidden = (int)buttons_.size() - hidden_;
    for (int i = firstHidden; i < (int)cmds_.size(); ++i) {
        const size_t mi = menu_->AddItem(cmds_[(size_t)i].label, cmds_[(size_t)i].glyph);
        (void)mi;
    }
    menu_->SetOwner(this);
    menu_->SetAnchor(Rect(overflowRect_.x, rect_.y + rect_.h - 4.f, overflowRect_.w, overflowRect_.h));
    menu_->SetPlacement(1);   // 上面放不下就往下翻
    menu_->SetGap(2.f);
    menu_->SetOnPick([this, firstHidden](size_t idx) {
        Invoke(firstHidden + (int)idx);
    });
    menu_->SetOnClosed([this] {
        overflowPressed_ = false;
        Invalidate();
    });
    overflowPressed_ = true;
    menu_->Open();
    Invalidate();
}

void CommandBarFlyout::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    if (hidden_ > 0 && overflowRect_.Contains(p)) {
        overflowPressed_ = true;
        SetStateBit(ControlState::Pressed, true);
        Invalidate();
        return;
    }
    Panel::OnPointerDown(p);
}

void CommandBarFlyout::OnPointerUp(const Point& p) {
    if (overflowPressed_) {
        overflowPressed_ = false;
        SetStateBit(ControlState::Pressed, false);
        if (overflowRect_.Contains(p)) OpenOverflow();
        Invalidate();
        return;
    }
    Panel::OnPointerUp(p);
}

void CommandBarFlyout::OnPointerMove(const Point& p) {
    const bool hot = hidden_ > 0 && overflowRect_.Contains(p);
    if (hot != overflowHot_) {
        overflowHot_ = hot;
        Invalidate();
    }
    Panel::OnPointerMove(p);
}

void CommandBarFlyout::OnPointerLeave() {
    if (!overflowHot_) return;
    overflowHot_ = false;
    Invalidate();
}

void CommandBarFlyout::PaintCore(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    (void)renderer;
    if (overflowRect_.Empty()) return;

    if (overflowPressed_) dl.FillRound(overflowRect_, 4.f, overPress_);
    else if (overflowHot_) dl.FillRound(overflowRect_, 4.f, overHover_);

    // "…" 三个点，比画字体稳（不用管字体有没有这个字形）
    const float cy = overflowRect_.CY();
    const float cx = overflowRect_.CX();
    const float r = 1.5f;
    for (int i = -1; i <= 1; ++i) {
        dl.FillRound(Rect(cx + (float)i * 6.f - r, cy - r, r * 2.f, r * 2.f), r, overFg_);
    }
}

} // namespace xgui
