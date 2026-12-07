// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Menu.h"

#include "xgui/Renderer.h"
#include "xgui/ShadowTypes.h"
#include "xgui/Shapes.h"

#include "Support.h"

#include <algorithm>

namespace xgui {

Menu::Menu() : Popup("menu") {
    SetModal(false);
    SetDismissOnOutside(true);
    A11y().role = "menu";
    TabIndex = -1;
    spec_.lineHeight = 20.f;
    shortcutSpec_.lineHeight = 20.f;
    shortcutSpec_.align = 2;   // 右对齐
}

size_t Menu::AddItem(std::wstring text, uint32_t glyph) {
    Item it;
    it.text = std::move(text);
    it.glyph = glyph;
    items_.push_back(std::move(it));
    return items_.size() - 1;
}

size_t Menu::AddItem(std::wstring text, std::wstring shortcut, uint32_t glyph) {
    size_t i = AddItem(std::move(text), glyph);
    items_[i].shortcut = std::move(shortcut);
    return i;
}

size_t Menu::AddToggle(std::wstring text, bool checked, uint32_t glyph) {
    size_t i = AddItem(std::move(text), glyph);
    items_[i].checked = checked;
    items_[i].danger = false;
    return i;
}

void Menu::AddSeparator() {
    Item it;
    it.separator = true;
    items_.push_back(std::move(it));
}

void Menu::SetChecked(size_t i, bool on) {
    if (i < items_.size() && items_[i].checked != on) {
        items_[i].checked = on;
        Invalidate();
    }
}

bool Menu::Checked(size_t i) const {
    return i < items_.size() && items_[i].checked;
}

void Menu::SetEnabledItem(size_t i, bool on) {
    if (i < items_.size()) items_[i].enabled = on;
}

void Menu::SetDanger(size_t i, bool on) {
    if (i < items_.size()) items_[i].danger = on;
}

void Menu::SetText(size_t i, std::wstring text) {
    if (i < items_.size()) items_[i].text = std::move(text);
}

void Menu::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    cardBg_ = s.ColorOf("popup.bg", Color::Hex(0xFFFFFFFF));
    cardStroke_ = s.ColorOf("popup.stroke", Color::Hex(0x14000000));
    itemFg_ = s.ColorOf("menu.item.fg", Color::Hex(0xFF1B1B1B));
    itemFgDisabled_ = s.ColorOf("menu.item.fg.disabled", Color::Hex(0xFFBDBDBD));
    itemHover_ = s.ColorOf("menu.item.hover", Color::Hex(0x0F000000));
    accent_ = s.ColorOf("menu.check.fg", Color::Hex(0xFF0F6CBD));
    dangerFg_ = s.ColorOf("menu.danger.fg", Color::Hex(0xFFC42B1C));
    sepColor_ = s.ColorOf("menu.sep", Color::Hex(0x14000000));
    radius_ = s.Number("popup.radius", radius_);
    padV_ = s.Number("menu.pad.y", padV_);
    padH_ = s.Number("menu.pad.x", padH_);
    rowH_ = s.Number("menu.item.height", rowH_);
    rowPadX_ = s.Number("menu.item.padX", rowPadX_);
    iconSize_ = s.Number("menu.icon.size", iconSize_);
    gap_ = s.Number("menu.gap", gap_);
    shortcutGap_ = s.Number("menu.shortcut.gap", shortcutGap_);
    sepH_ = s.Number("menu.sep.height", sepH_);
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    spec_.size = s.Number("menu.font.size", 14.f);
    shortcutSpec_ = spec_;
    shortcutSpec_.size = s.Number("menu.shortcut.size", 12.f);
}

bool Menu::HasIconColumn() const {
    if (!checkGlyph_) {
        for (const Item& it : items_) {
            if (!it.separator && it.glyph) return true;
        }
        return false;
    }
    // 有勾选字形时，只要有一项被勾就要留槽；否则勾会压到文字上
    for (const Item& it : items_) {
        if (!it.separator && (it.glyph || it.checked)) return true;
    }
    return false;
}

Size Menu::MeasurePopup(Renderer* r, const Rect& client) {
    float contentW = 0.f;
    float h = padV_ * 2.f;
    const float iconCol = HasIconColumn() ? iconSize_ + gap_ : 0.f;
    for (size_t i = 0; i < items_.size(); ++i) {
        const Item& it = items_[i];
        if (it.separator) {
            h += sepH_;
            continue;
        }
        h += rowH_;
        float w = rowPadX_ * 2.f + iconCol;
        if (r && !it.text.empty()) {
            uint32_t handle = r->AddText(it.text, spec_, 1e6f);
            w += r->TextBounds(handle).w;
        } else {
            w += it.text.size() * spec_.size;
        }
        if (!it.shortcut.empty() && r) {
            uint32_t sh = r->AddText(it.shortcut, shortcutSpec_, 1e6f);
            w += shortcutGap_ + r->TextBounds(sh).w;
        }
        contentW = (std::max)(contentW, w);
    }
    contentW = (std::max)(contentW, minW_);
    contentH_ = h;
    // 勾选列：勾和图标共用一个 16px 槽位，所以上面已经算过 iconSize_
    float wantW = (std::min)(contentW, client.w - 16.f);
    // 视口高度：条目多时封顶，剩下的靠滚动（maxH_ 由调用方给，比如 ComboBox 限 8 行）
    float cap = (maxH_ > 0.f) ? maxH_ : (client.h - 16.f);
    float wantH = (std::min)(h, (std::min)(cap, client.h - 16.f));

    // 覆盖式下拉：把当前选中那一行顶到锚点控件的位置上（而不是永远第一行）
    if (coverRow_ >= 0) {
        float rowOffset = padV_;
        for (int k = 0; k < coverRow_ && k < (int)items_.size(); ++k)
            rowOffset += items_[(size_t)k].separator ? sepH_ : rowH_;
        SetAnchorBiasY(-rowOffset);
    }
    scrollY_ = Clampf(scrollY_, 0.f, (std::max)(0.f, contentH_ - wantH));
    return Size{ wantW, wantH };
}

void Menu::Arrange(const Rect& r) {
    Popup::Arrange(r);
    // 列表被窗口边界挤偏之后，靠滚动补偿把"选中那一行"重新对回锚点控件。
    // 只在 MeasurePopup 里对齐是不够的，那时候还不知道最终摆在哪。
    if (coverRow_ < 0 || rect_.Empty()) return;
    float rowOffset = padV_;
    for (int k = 0; k < coverRow_ && k < (int)items_.size(); ++k)
        rowOffset += items_[(size_t)k].separator ? sepH_ : rowH_;
    float want = rect_.y + padV_ + rowOffset - Anchor().y;
    float maxScroll = (std::max)(0.f, contentH_ - rect_.h);
    scrollY_ = Clampf(want, 0.f, maxScroll);
}

float Menu::RowTop(size_t i) const {
    float y = rect_.y + padV_ - scrollY_;
    for (size_t k = 0; k < i; ++k) y += items_[k].separator ? sepH_ : rowH_;
    return y;
}

int Menu::IndexAt(const Point& p) const {
    if (rect_.Empty() || p.x < rect_.x || p.x > rect_.R()) return -1;
    float y = rect_.y + padV_ - scrollY_;
    for (size_t i = 0; i < items_.size(); ++i) {
        float h = items_[i].separator ? sepH_ : rowH_;
        if (p.y >= y && p.y < y + h) return items_[i].separator ? -1 : (int)i;
        y += h;
    }
    return -1;
}

void Menu::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    PaintCard(dl, rect_, radius_, cardBg_, cardStroke_);

    // 条目超出视口时整块裁剪，滚出去的不能糊在卡片外面
    dl.PushClip(rect_);

    const std::wstring& regFamily = renderer.FamilyOfFile(L"icons.ttf");
    TextSpec iconSpec = spec_;
    iconSpec.family = regFamily.empty() ? detail::PickIconFont(renderer, L"") : regFamily;
    iconSpec.size = iconSize_;

    for (size_t i = 0; i < items_.size(); ++i) {
        const Item& it = items_[i];
        float top = RowTop(i);
        const float rowExt = it.separator ? sepH_ : rowH_;
        if (top + rowExt <= rect_.y || top >= rect_.B()) continue;
        if (it.separator) {
            float y = top + sepH_ * 0.5f;
            dl.Line(Point(rect_.x + rowPadX_, y), Point(rect_.R() - rowPadX_, y), 1.f, sepColor_);
            continue;
        }

        Rect row(rect_.x + padH_, top, rect_.w - padH_ * 2.f, rowH_);
        bool hot = (int)i == hot_ || (int)i == active_;
        if (hot && it.enabled) {
            // 菜单是浮层，整张菜单的悬停淡入跟着 HoverT 走；
            // 项与项之间还是立刻跟手，换项要跟得上指针
            const float hovT = HoverT() > 0.01f ? HoverT() : 1.f;
            dl.FillRound(row, (std::max)(2.f, radius_ - 2.f),
                         itemHover_.WithAlpha(itemHover_.a * hovT));
        }

        float x = row.x + rowPadX_;
        // 槽位：勾选优先，没有勾再放图标；整张菜单都没有这类内容时不占位
        const float iconCol = HasIconColumn() ? iconSize_ + gap_ : 0.f;
        if (it.checked && checkGlyph_) {
            TextSpec cs = iconSpec;
            cs.size = iconSize_ - 2.f;
            std::wstring ch(1, (wchar_t)checkGlyph_);
            uint32_t gh = renderer.AddText(ch, cs, cs.size);
            Rect gb = renderer.TextBounds(gh);
            dl.Text(gh, Rect(x, detail::CenterY(row, gb.h), iconSize_, gb.h), accent_);
        } else if (it.glyph) {
            std::wstring ch(1, (wchar_t)it.glyph);
            uint32_t gh = renderer.AddText(ch, iconSpec, iconSpec.size);
            Rect gb = renderer.TextBounds(gh);
            dl.Text(gh, Rect(x, detail::CenterY(row, gb.h), iconSize_, gb.h),
                    it.enabled ? itemFg_ : itemFgDisabled_);
        }
        x += iconCol;

        Color fg = !it.enabled ? itemFgDisabled_ : (it.danger ? dangerFg_ : itemFg_);
        if (!it.text.empty()) {
            uint32_t th = renderer.AddText(it.text, spec_, 1e6f);
            Rect tb = renderer.TextBounds(th);
            dl.Text(th, Rect(x, detail::CenterY(row, tb.h), tb.w + 1.f, tb.h), fg);
        }
        if (!it.shortcut.empty()) {
            uint32_t sh = renderer.AddText(it.shortcut, shortcutSpec_, 1e6f);
            Rect sb = renderer.TextBounds(sh);
            dl.Text(sh, Rect(row.R() - rowPadX_ - sb.w, detail::CenterY(row, sb.h), sb.w + 1.f, sb.h),
                    it.enabled ? Color::Hex(0xFF8A8A8A) : itemFgDisabled_);
        }
    }
    dl.PopClip();

    // 滚动条放左侧：下拉的右边缘要和控件对齐，右边没地方放；左侧本来就有勾选列
    if (contentH_ > rect_.h + 0.5f) {
        const float trackH = rect_.h - 8.f;
        float thumbH = (std::max)(24.f, trackH * (rect_.h / contentH_));
        float maxScroll = contentH_ - rect_.h;
        float t = maxScroll > 0.f ? (scrollY_ / maxScroll) : 0.f;
        float thumbY = rect_.y + 4.f + (trackH - thumbH) * t;
        dl.FillRound(Rect(rect_.x + 3.f, thumbY, 3.f, thumbH), 1.5f, Color::Black(0.28f));
    }
}

bool Menu::OnWheel(const Point& p, float delta) {
    (void)p;
    if (contentH_ <= rect_.h + 0.5f) return false;
    float maxScroll = contentH_ - rect_.h;
    scrollY_ -= delta * rowH_ * 2.f;
    if (scrollY_ < 0.f) scrollY_ = 0.f;
    if (scrollY_ > maxScroll) scrollY_ = maxScroll;
    Invalidate();
    return true;
}

void Menu::OnPointerDown(const Point& p) {
    pressed_ = IndexAt(p);
}

void Menu::OnPointerUp(const Point& p) {
    int idx = IndexAt(p);
    if (idx >= 0 && idx == pressed_) Activate(idx);
    pressed_ = -1;
}

void Menu::OnPointerMove(const Point& p) {
    int idx = IndexAt(p);
    if (idx != hot_) {
        hot_ = idx;
        Invalidate();
    }
}

void Menu::Activate(int idx) {
    if (idx < 0 || idx >= (int)items_.size()) return;
    const Item& it = items_[idx];
    if (it.separator || !it.enabled) return;
    size_t pick = (size_t)idx;
    Close();
    if (onPick_) onPick_(pick);
}

bool Menu::PopupKey(int vk) {
    // 上下移动高亮（跳过分隔线），回车落定
    if (vk == 0x26 || vk == 0x28) {
        int dir = vk == 0x26 ? -1 : 1;
        int n = (int)items_.size();
        int cur = active_;
        for (int step = 1; step <= n; ++step) {
            int cand = (cur + dir * step + n * 2) % n;
            if (!items_[cand].separator && items_[cand].enabled) {
                active_ = cand;
                Invalidate();
                return true;
            }
        }
        return true;
    }
    if (vk == 0x0D) {
        if (active_ >= 0) Activate(active_);
        return true;
    }
    if (vk == 0x1B) {
        Close();
        return true;
    }
    return false;
}

} // namespace xgui
