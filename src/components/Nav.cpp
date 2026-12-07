// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Nav.h"

#include "xgui/Shapes.h"

#include "Support.h"
namespace xgui {

Nav::Nav() : Control("nav") {
    SetElevationMotion(0.f);
    A11y().role = "navigation";
}

void Nav::AddItem(std::wstring text, uint32_t glyph) {
    items_.push_back(Item{ std::move(text), glyph });
    Invalidate();
}

void Nav::SetSelected(int i) {
    if (i < 0 || i >= (int)items_.size() || i == selected_) return;
    selected_ = i;
    Invalidate();
}

int Nav::IndexAt(const Point& p) const {
    if (rect_.Empty() || items_.empty()) return -1;
    float top = rect_.y + padY_;
    float x0 = rect_.x, x1 = rect_.R() - padX_;
    if (p.x < x0 || p.x > x1 || p.y < top) return -1;
    int idx = (int)((p.y - top) / itemH_);
    return idx < 0 || idx >= (int)items_.size() ? -1 : idx;
}

void Nav::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    pressed_ = IndexAt(p);
}

void Nav::OnPointerMove(const Point& p) {
    int idx = Disabled() ? -1 : IndexAt(p);
    if (idx != hot_) {
        hot_ = idx;
        Invalidate();
    }
}

void Nav::OnActivate() {
    if (Disabled()) return;
    if (pressed_ < 0 || pressed_ >= (int)items_.size()) return;
    int idx = pressed_;
    if (idx != selected_) {
        selected_ = idx;
        Invalidate();
        if (onSelect_) onSelect_(idx);
    }
}

Size Nav::Measure(const Size& available, Renderer*) {
    float h = padY_ * 2.f + items_.size() * itemH_;
    return Size{ (std::min)(available.w, 220.f), (std::min)(h, available.h) };
}

void Nav::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("nav.bg", Color::Hex(0xFFF0F0F0));
    itemHover_ = s.ColorOf("nav.item.hover", Color::Hex(0x0F000000));
    itemSelected_ = s.ColorOf("nav.item.selected", Color::Hex(0x140F6CBD));
    itemText_ = s.ColorOf("nav.item.fg", Color::Hex(0xFF424242));
    itemTextSel_ = s.ColorOf("nav.item.fg.selected", Color::Hex(0xFF1B1B1B));
    accent_ = s.ColorOf("nav.accent", Color::Hex(0xFF0F6CBD));
    barColor_ = s.ColorOf("nav.bar", accent_);
    disabledColor_ = s.ColorOf("text.disabled", detail::DisabledForeground(GetTheme() && GetTheme()->Dark()));
    focusRing_ = s.ColorOf("focusRing", accent_);
    padX_ = s.Number("nav.padX", padX_);
    padY_ = s.Number("nav.padY", padY_);
    itemH_ = s.Number("nav.item.height", itemH_);
    radius_ = s.Number("nav.radius", radius_);
    barW_ = s.Number("nav.bar.width", barW_);
    iconSize_ = s.Number("nav.icon.size", iconSize_);
    gap_ = s.Number("nav.gap", gap_);
    spec_.family = s.TextOf("nav.font.family", spec_.family.c_str());
    spec_.size = s.Number("nav.font.size", 14.f);
    spec_.weight = 400;
    spec_.lineHeight = s.Number("nav.font.line", 20.f);
    iconFile_ = s.TextOf("icon.file.regular", iconFile_.c_str());
}

void Nav::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    if (bg_.a > 0.f) dl.FillRect(rect_, bg_);

    const std::wstring& reg = renderer.FamilyOfFile(iconFile_);
    TextSpec iconSpec;
    iconSpec.family = reg.empty() ? detail::PickIconFont(renderer, L"") : reg;
    iconSpec.size = iconSize_;
    iconSpec.align = 1;

    const bool dis = Disabled();
    // 悬停底色跟着"鼠标在不在控件里"淡入淡出；行与行之间还是立刻跟手
    const float hovT = HoverT();

    for (size_t i = 0; i < items_.size(); ++i) {
        float y = rect_.y + padY_ + (float)i * itemH_;
        // 照 Win11 NavigationView：选中底从导航栏左缘贴边起，右边留一个 padX
        Rect row(rect_.x, y, rect_.w - padX_, itemH_ - 2.f);
        bool sel = (int)i == selected_;
        bool hovered = (int)i == hot_;

        if (sel) {
            dl.FillRound(row, radius_, itemSelected_);
            // 选中竖条：3x16 圆角条，垂直居中贴在左缘
            const float barH = 16.f;
            dl.FillRound(Rect(row.x, row.CY() - barH * 0.5f, barW_, barH), barW_ * 0.5f,
                         barColor_);
        } else if (!dis && hovered && hovT > 0.01f) {
            dl.FillRound(row, radius_, itemHover_.WithAlpha(itemHover_.a * hovT));
        }

        const Color fg = dis ? disabledColor_ : (sel ? itemTextSel_ : itemText_);
        float x = row.x + padX_ + 8.f;
        if (items_[i].glyph) {
            std::wstring ch(1, (wchar_t)items_[i].glyph);
            uint32_t gh = renderer.AddText(ch, iconSpec, iconSpec.size);
            Rect gb = renderer.TextBounds(gh);
            dl.Text(gh, Rect(x, detail::CenterY(row, gb.h), iconSize_, gb.h), fg);
            x += iconSize_ + gap_;
        }

        TextSpec ts = spec_;
        uint32_t th = renderer.AddText(items_[i].text, ts, row.w);
        Rect tb = renderer.TextBounds(th);
        dl.Text(th, Rect(x, detail::CenterY(row, tb.h), tb.w + 1.f, tb.h), fg);

        // 键盘导航进来时，焦点落在"当前选中行"上，环只包这一行
        if (sel && HasState(ControlState::Focused) && FocusVisible()) {
            dl.StrokeRound(row.Inflate(1.f), radius_ + 1.f, 2.f, focusRing_);
        }
    }
}

} // namespace xgui
