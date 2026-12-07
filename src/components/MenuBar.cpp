// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/MenuBar.h"

#include "xgui/Shapes.h"
#include "xgui/components/Menu.h"

#include "Support.h"

#include <algorithm>

namespace xgui {

MenuBar::MenuBar() : Control("menubar") {
    spec_.size = 13.f;
    spec_.weight = 400;
    spec_.align = 1;
    A11y().role = "menubar";
}

MenuBar::~MenuBar() {
    // 先把回调摘掉：Close() 会走 onClosed，那时候 this 已经在析构里了
    if (menu_) {
        menu_->SetOnClosed(nullptr);
        menu_->Close();
        menu_.reset();
    }
}

void MenuBar::AddItem(std::wstring text, std::function<void(Menu&)> fill) {
    Item it;
    it.text = std::move(text);
    it.fill = std::move(fill);
    items_.push_back(std::move(it));
    Invalidate();
}

void MenuBar::ClearItems() {
    CloseMenu();
    items_.clear();
    hot_ = -1;
    pressed_ = -1;
    Invalidate();
}

void MenuBar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    fg_ = s.ColorOf("menubar.fg", Color::Hex(0xFF1B1B1B));
    fgOpen_ = s.ColorOf("menubar.fg.open", Color::Hex(0xFF1B1B1B));
    hoverBg_ = s.ColorOf("menubar.bg.hover", Color::Hex(0x0F000000));
    pressBg_ = s.ColorOf("menubar.bg.press", Color::Hex(0x17000000));
    openBg_ = s.ColorOf("menubar.bg.open", Color::Hex(0x0F000000));
    h_ = s.Number("menubar.height", h_);
    padX_ = s.Number("menubar.padx", padX_);
    gap_ = s.Number("menubar.gap", gap_);
    spec_.size = s.Number("menubar.font.size", spec_.size);
    LayoutItems();
}

Size MenuBar::Measure(const Size& available, Renderer* renderer) {
    float w = 0.f;
    for (size_t i = 0; i < items_.size(); ++i) {
        if (renderer) {
            uint32_t th = renderer->AddText(items_[i].text, spec_, 1000.f);
            items_[i].textW = renderer->TextBounds(th).w;
        }
        w += items_[i].textW + padX_ * 2.f;
        if (i + 1 < items_.size()) w += gap_;
    }
    // 没量到（renderer 为空）时先按字号估一个，别返回 0 让父容器以为没有内容
    if (w <= 0.f && !items_.empty()) w = (float)items_.size() * 64.f;
    const float h = available.h > 0.f ? (std::min)(h_, available.h) : h_;
    return Size{ available.w > 0.f ? (std::min)(w, available.w) : w, h };
}

void MenuBar::Arrange(const Rect& r) {
    rect_ = r;
    rect_.h = (std::min)(rect_.h, h_);
    LayoutItems();
}

void MenuBar::LayoutItems() {
    float x = rect_.x;
    for (size_t i = 0; i < items_.size(); ++i) {
        const float w = items_[i].textW + padX_ * 2.f;
        items_[i].r = Rect(x, rect_.y, w, rect_.h);
        x += w + gap_;
    }
}

Rect MenuBar::ItemRect(int i) const {
    if (i < 0 || i >= (int)items_.size()) return Rect();
    return items_[(size_t)i].r;
}

int MenuBar::IndexAt(const Point& p) const {
    for (int i = 0; i < (int)items_.size(); ++i)
        if (items_[(size_t)i].r.Contains(p)) return i;
    return -1;
}

void MenuBar::OpenItem(int i) {
    if (i < 0 || i >= (int)items_.size()) return;
    if (open_ == i && menu_) return;

    // 换菜单就地换：菜单栏切换本来就是瞬切，不给旧的播退场
    menu_.reset();
    open_ = -1;

    menu_ = std::make_unique<Menu>();
    if (items_[(size_t)i].fill) items_[(size_t)i].fill(*menu_);
    menu_->SetOwner(this);
    // 锚点用客户区坐标：本控件在页面里是绝对坐标，项矩形再加一次控件原点
    const Rect ir = items_[(size_t)i].r;
    menu_->SetAnchor(Rect(ir.x, rect_.y, ir.w, rect_.h));
    menu_->SetPlacement(0);
    menu_->SetGap(2.f);
    menu_->SetOnClosed([this] {
        open_ = -1;
        SetStateBit(ControlState::Expanded, false);
        Invalidate();
    });

    open_ = i;
    hot_ = i;
    SetStateBit(ControlState::Expanded, true);
    menu_->Open();
    Invalidate();
}

void MenuBar::CloseMenu() {
    if (!menu_) return;
    menu_->Close();
    menu_.reset();
    open_ = -1;
    SetStateBit(ControlState::Expanded, false);
    Invalidate();
}

void MenuBar::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    pressed_ = IndexAt(p);
    if (pressed_ >= 0) SetStateBit(ControlState::Pressed, true);
}

void MenuBar::OnPointerUp(const Point& p) {
    const int i = pressed_;
    pressed_ = -1;
    SetStateBit(ControlState::Pressed, false);
    if (i < 0 || i != IndexAt(p)) return;
    if (open_ == i) CloseMenu();
    else OpenItem(i);
}

void MenuBar::OnPointerMove(const Point& p) {
    if (Disabled()) return;
    const int i = IndexAt(p);
    if (i != hot_) {
        hot_ = i;
        Invalidate();
    }
    // 菜单开着时横向换项：直接换菜单，不用再点一下
    if (open_ >= 0 && i >= 0 && i != open_) OpenItem(i);
}

void MenuBar::OnPointerLeave() {
    if (hot_ < 0) return;
    hot_ = -1;
    Invalidate();
}

void MenuBar::OnActivate() {
    if (Disabled()) return;
    if (open_ >= 0) CloseMenu();
    else if (!items_.empty()) OpenItem(0);
}

void MenuBar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty() || items_.empty()) return;

    const bool dis = Disabled();
    for (int i = 0; i < (int)items_.size(); ++i) {
        const Item& it = items_[(size_t)i];
        const bool isOpen = (i == open_);
        const bool isHot = (i == hot_);
        const bool isDown = (i == pressed_);

        if (isOpen) {
            dl.FillRound(it.r, 4.f, openBg_);
        } else if (isDown) {
            dl.FillRound(it.r, 4.f, pressBg_);
        } else if (isHot) {
            dl.FillRound(it.r, 4.f, hoverBg_);
        }

        Color fg = dis ? Color::Hex(0xFFBDBDBD) : (isOpen ? fgOpen_ : fg_);
        uint32_t th = renderer.AddText(it.text, spec_, it.r.w);
        Rect tb = renderer.TextBounds(th);
        dl.Text(th, Rect(it.r.x, detail::CenterY(it.r, tb.h), it.r.w, tb.h), fg);
    }
}

Rect MenuBar::DamageBounds(const Renderer&) const {
    // 下拉菜单是独立浮层，脏区只算自己这一条
    return rect_;
}

} // namespace xgui
