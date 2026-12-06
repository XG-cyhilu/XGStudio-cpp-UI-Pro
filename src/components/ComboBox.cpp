// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/ComboBox.h"

#include "xgui/Popup.h"
#include "xgui/Renderer.h"
#include "xgui/Shapes.h"
#include "xgui/components/Menu.h"

#include "Support.h"

#include <algorithm>

namespace xgui {

ComboBox::ComboBox() : Control("combo") {
    spec_.lineHeight = 20.f;
    A11y().role = "combobox";
}

ComboBox::~ComboBox() {
    if (menu_) menu_->Close();
}

void ComboBox::AddItem(std::wstring text) {
    items_.push_back(std::move(text));
    if (selected_ < 0) selected_ = 0;
    SyncDrop();
}

void ComboBox::SetItems(const std::vector<std::wstring>& items) {
    items_ = items;
    if (selected_ >= (int)items_.size()) selected_ = items.empty() ? -1 : 0;
    SyncDrop();
}

void ComboBox::SetSelected(int i) {
    if (i < -1 || i >= (int)items_.size()) return;
    if (i == selected_) return;
    selected_ = i;
    SyncDrop();
    Invalidate();
    if (onChange_) onChange_(i);
}

std::wstring ComboBox::SelectedText() const {
    if (selected_ < 0 || selected_ >= (int)items_.size()) return std::wstring();
    return items_[selected_];
}

void ComboBox::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("combo.bg", Color::Hex(0xFFFFFFFF));
    bgHover_ = s.ColorOf("combo.bg.hover", Color::Hex(0xFFF9F9F9));
    bgPressed_ = s.ColorOf("combo.bg.pressed", Color::Hex(0xFFF3F3F3));
    bgDisabled_ = s.ColorOf("combo.bg.disabled", Color::Hex(0xFFF5F5F5));
    fg_ = s.ColorOf("combo.fg", Color::Hex(0xFF1B1B1B));
    fgPlaceholder_ = s.ColorOf("combo.fg.placeholder", Color::Hex(0xFF8A8A8A));
    fgDisabled_ = s.ColorOf("combo.fg.disabled", Color::Hex(0xFFBDBDBD));
    chevronColor_ = s.ColorOf("combo.chevron", Color::Hex(0xFF5C5C5C));
    stroke_ = s.ColorOf("combo.stroke", Color::Hex(0xFFD6D6D6));
    strokeHover_ = s.ColorOf("combo.stroke.hover", Color::Hex(0xFFB4B4B4));
    focusRing_ = s.ColorOf("combo.focusRing", Color::Hex(0xFF1B1B1B));
    radius_ = s.Number("combo.radius", radius_);
    padH_ = s.Number("combo.paddingH", padH_);
    minH_ = s.Number("combo.minHeight", minH_);
    chevronSize_ = s.Number("combo.chevron.size", chevronSize_);
    gap_ = s.Number("combo.gap", gap_);
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    spec_.size = s.Number("combo.font.size", 14.f);
    spec_.lineHeight = s.Number("combo.font.line", 20.f);
    iconFile_ = s.TextOf("icon.file.regular", L"icons.ttf");
}

Size ComboBox::Measure(const Size& available, Renderer* renderer) {
    float w = padH_ * 2.f + chevronSize_ + gap_;
    float h = minH_;
    std::wstring t = SelectedText();
    if (t.empty()) t = placeholder_;
    if (renderer && !t.empty()) {
        uint32_t handle = renderer->AddText(t, spec_, 1e6f);
        Rect b = renderer->TextBounds(handle);
        w += b.w;
        h = (std::max)(h, b.h + 8.f);
    } else {
        w += 80.f;
    }
    // 下拉框默认给一个最窄宽度，不然空的时候细成一条线
    w = (std::max)(w, 120.f);
    w = (std::min)(w, available.w);
    return Size{ w, (std::min)(h, available.h) };
}

void ComboBox::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    bool open = DropOpen();
    // 展开状态视作满按下，收合时回落
    const float prsT = dis ? 0.f : (open ? 1.f : PressT());
    const float hovT = dis ? 0.f : HoverT();

    Color bg = dis ? bgDisabled_ : Blend(bg_, bgHover_, bgPressed_, hovT, prsT);
    Color st = dis ? stroke_ : Blend(stroke_, strokeHover_, strokeHover_, (std::max)(hovT, prsT), 0.f);

    dl.FillRound(rect_, radius_, bg);
    dl.StrokeRound(rect_, radius_, 1.f, st);

    // 焦点环：只在键盘进来时画（Fluent 的输入模态规则）
    if (HasState(ControlState::Focused) && FocusVisible() && !dis) {
        dl.StrokeRound(rect_.Inflate(1.5f), radius_ + 1.5f, 2.f, focusRing_);
    }

    float right = rect_.R() - padH_;

    // 箭头
    const std::wstring& fam = renderer.FamilyOfFile(iconFile_);
    if (chevron_) {
        TextSpec cs;
        cs.family = fam.empty() ? detail::PickIconFont(renderer, L"") : fam;
        cs.size = chevronSize_;
        cs.align = 1;
        std::wstring ch(1, (wchar_t)chevron_);
        uint32_t gh = renderer.AddText(ch, cs, cs.size);
        Rect gb = renderer.TextBounds(gh);
        dl.Text(gh, Rect(right - chevronSize_, detail::CenterY(rect_, gb.h), chevronSize_, gb.h),
                dis ? fgDisabled_ : chevronColor_);
        right -= chevronSize_ + gap_;
    }

    std::wstring t = SelectedText();
    bool isPlaceholder = t.empty();
    if (isPlaceholder) t = placeholder_;
    if (!t.empty()) {
        uint32_t th = renderer.AddText(t, spec_, (std::max)(0.f, right - (rect_.x + padH_)));
        Rect tb = renderer.TextBounds(th);
        dl.PushClip(rect_.Inflate(-2.f));
        dl.Text(th, Rect(rect_.x + padH_, detail::CenterY(rect_, tb.h), tb.w + 1.f, tb.h),
                dis ? Color::Hex(0xFFBDBDBD) : (isPlaceholder ? fgPlaceholder_ : fg_));
        dl.PopClip();
    }
}

void ComboBox::SyncDrop() {
    if (!menu_) return;
    // 条目变了就把菜单整个丢掉（析构会自动摘栈），下次展开重建
    if (menu_->Count() != items_.size()) {
        menu_->Close();
        menu_.reset();
    }
}

void ComboBox::OpenDrop() {
    if (items_.empty()) return;
    if (!menu_) {
        menu_ = std::make_unique<Menu>();
        // 下拉框的列表从横中线向上下展开，和菜单那种整块下滑不是一回事
        menu_->SetEnterStyle(Popup::EnterStyle::ExpandVertical);
        // 就地展开本来就短，120ms 收尾；进出场都走对称的 S 曲线，
        // 展开和收起像同一个动作倒放，而不是两种手感
        menu_->SetTiming(0.12f, 0.08f, curves::easyEase, curves::easyEase);
        menu_->SetCheckGlyph(check_);
        menu_->SetMinWidth(rect_.w);
        for (size_t i = 0; i < items_.size(); ++i) {
            menu_->AddItem(items_[i]);
            menu_->SetChecked(i, (int)i == selected_);
        }
        menu_->SetOnPick([this](size_t idx) {
            SetSelected((int)idx);
        });
        menu_->SetOnClosed([this] {
            SetStateBit(ControlState::Expanded, false);
            Invalidate();
        });
    }
    // 每次打开前刷新勾选：条目可能被外部改过
    for (size_t i = 0; i < items_.size(); ++i) menu_->SetChecked(i, (int)i == selected_);

    menu_->SetOwner(this);
    menu_->SetAnchor(ScreenBounds());
    menu_->SetPlacement(0);
    menu_->SetMatchAnchorWidth(true);
    // Fluent 的下拉是盖住控件本体的：第一项正好压在 ComboBox 上，手指不用移动
    menu_->SetCoverAnchor(true);
    menu_->SetGap(0.f);
    menu_->SetActiveItem(selected_);
    // 覆盖式下拉：让"当前选中那一行"压在 ComboBox 上，而不是永远第一行
    menu_->SetCoverRow(selected_ >= 0 ? selected_ : 0);
    // 最多露 8 行，再多就在左侧出滚动条
    menu_->SetMaxHeight(8.f * 32.f + 8.f);
    bool first = !DropOpen();
    if (first) {
        SetStateBit(ControlState::Expanded, true);
        Invalidate();
    }
    menu_->Open();
}

void ComboBox::CloseDrop() {
    if (menu_) menu_->Close();
}

bool ComboBox::DropOpen() const {
    return menu_ && menu_->IsOpen();
}

void ComboBox::OnPointerDown(const Point& p) {
    (void)p;
    // 这里不再 toggle：弹层开着时点回本控件由 PopupHost 负责收起并吞掉这次点击，
    // 两边都 toggle 就会"关掉又被 up 打开"。打开动作统一走 OnActivate。
}

void ComboBox::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (DropOpen()) CloseDrop();
    else OpenDrop();
}

void ComboBox::OnKeyDown(int vk) {
    if (HasState(ControlState::Disabled)) return;
    switch (vk) {
    case 0x28: {   // Down
        if (items_.empty()) return;
        int next = (selected_ + 1) % (int)items_.size();
        SetSelected(next);
        return;
    }
    case 0x26: {   // Up
        if (items_.empty()) return;
        int prev = (selected_ <= 0 ? (int)items_.size() : selected_) - 1;
        SetSelected(prev);
        return;
    }
    case 0x0D:     // Enter / Space
    case 0x20: {
        if (DropOpen()) CloseDrop();
        else OpenDrop();
        return;
    }
    case 0x1B: {
        if (DropOpen()) CloseDrop();
        return;
    }
    default:
        break;
    }
}

} // namespace xgui

