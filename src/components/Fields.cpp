// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Fields.h"

#include "xgui/Shapes.h"

#include "Support.h"

#include <windows.h>

#include <cwchar>

namespace xgui {

// ---------------------------------------------------------------- PasswordBox

PasswordBox::PasswordBox() : Input("passwordbox") {
    SetPassword(true);
    A11y().role = "password box";
}

void PasswordBox::SetRevealed(bool on) {
    revealed_ = on;
    SetPassword(!on);
    Invalidate();
}

void PasswordBox::OnStyleChanged() {
    Input::OnStyleChanged();
}

void PasswordBox::OnPointerDown(const Point& p) {
    if (revealRect_.Contains(p)) {
        SetRevealed(!revealed_);
        return;
    }
    Input::OnPointerDown(p);
}

void PasswordBox::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    Input::Paint(renderer, dl, style);
    if (rect_.Empty()) return;

    // 眼睛按钮贴在右侧，点一下切明文
    float r = 16.f;
    revealRect_ = Rect(rect_.R() - 6.f - r, rect_.CY() - r * 0.5f, r, r);
    uint32_t cp = revealed_ ? eyeOn_ : (eyeOff_ ? eyeOff_ : eyeOn_);
    if (!cp) return;
    TextSpec g;
    const std::wstring& reg = renderer.FamilyOfFile(L"icons.ttf");
    const std::wstring& fill = renderer.FamilyOfFile(L"icons-filled.ttf");
    g.family = reg.empty() ? fill : reg;
    if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
    g.size = 14.f;
    g.align = 1;
    std::wstring ch(1, (wchar_t)cp);
    uint32_t h = renderer.AddText(ch, g, 30.f);
    Rect b = renderer.TextBounds(h);
    dl.Text(h, Rect(revealRect_.x + (r - b.w) * 0.5f, detail::CenterY(rect_, b.h), b.w, b.h),
            HasState(ControlState::Disabled) ? Color::Hex(0xFFBDBDBD) : Color::Hex(0xFF707070));
}

// ---------------------------------------------------------------- NumberBox

NumberBox::NumberBox() : Input("numberbox") { A11y().role = "spin button"; }

void NumberBox::SetValue(double v) { Commit(v, false); }

void NumberBox::Commit(double v, bool notify) {
    if (v < lo_) v = lo_;
    if (v > hi_) v = hi_;
    value_ = v;
    wchar_t buf[64];
    swprintf_s(buf, L"%g", v);
    SetText(buf);
    if (notify && onValue_) onValue_(value_);
}

void NumberBox::Step(double dir) {
    if (HasState(ControlState::Disabled)) return;
    Commit(value_ + step_ * dir, true);
}

Rect NumberBox::UpRect() const {
    float half = rect_.h * 0.5f;
    return Rect(rect_.R() - btnW_, rect_.y + 1.f, btnW_, half - 1.f);
}

Rect NumberBox::DownRect() const {
    float half = rect_.h * 0.5f;
    return Rect(rect_.R() - btnW_, rect_.y + half, btnW_, half - 1.f);
}

void NumberBox::OnPointerDown(const Point& p) {
    if (UpRect().Contains(p)) { Step(+1.0); return; }
    if (DownRect().Contains(p)) { Step(-1.0); return; }
    Input::OnPointerDown(p);
}

void NumberBox::OnKeyDown(int vk) {
    if (vk == VK_UP) { Step(+1.0); return; }
    if (vk == VK_DOWN) { Step(-1.0); return; }
    Input::OnKeyDown(vk);
}

void NumberBox::OnChar(wchar_t ch) {
    // 只吃数字、正负号、小数点
    if ((ch >= L'0' && ch <= L'9') || ch == L'.' || ch == L'-' || ch == L'+')
        Input::OnChar(ch);
}

void NumberBox::OnStyleChanged() {
    Input::OnStyleChanged();
    const StyleSnapshot& s = Style();
    btnW_ = s.Number("numberbox.button.width", 22.f);
    arrowSize_ = s.Number("numberbox.arrow", 9.f);
    arrowColor_ = s.ColorOf("numberbox.button", Color::Hex(0xFF424242));
    arrowHover_ = s.ColorOf("numberbox.button.hover", Color::Hex(0xFF1B1B1B));
}

void NumberBox::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    Input::Paint(renderer, dl, style);
    if (rect_.Empty()) return;
    bool dis = HasState(ControlState::Disabled);

    float x = rect_.R() - btnW_;
    dl.FillRect(Rect(x, rect_.y + 4.f, 1.f, rect_.h - 8.f), Color::Hex(0x14000000));

    // 两个三角：用两段递减的横线拼，DrawList 没有 path
    auto tri = [&](float cy, bool up) {
        float hw = arrowSize_ * 0.5f;
        int steps = 5;
        for (int i = 0; i < steps; ++i) {
            float t = (float)i / (steps - 1);
            float w = hw * (1.f - t * 0.75f) * 2.f;
            float y = up ? cy - hw + t * arrowSize_ * 0.55f : cy + hw - t * arrowSize_ * 0.55f;
            dl.FillRect(Rect(x + btnW_ * 0.5f - w * 0.5f, y, w, 1.4f),
                        dis ? Color::Hex(0xFFBDBDBD) : arrowColor_);
        }
    };
    Rect u = UpRect(), d = DownRect();
    tri(u.CY(), true);
    tri(d.CY(), false);
}

// ---------------------------------------------------------------- AutoSuggestBox

AutoSuggestBox::AutoSuggestBox() : Input("autosuggest") { A11y().role = "combo box"; }

Rect AutoSuggestBox::HitBounds() const {
    if (!open_ || items_.empty()) return Bounds();
    float h = (std::min)(items_.size() * itemH_ + panelPad_ * 2.f, itemH_ * 8.f + panelPad_ * 2.f);
    return Rect(rect_.x, rect_.y, rect_.w, rect_.h + gapY_ + h);
}

Rect AutoSuggestBox::DamageBounds(const Renderer&) const { return HitBounds().Inflate(4.f); }

void AutoSuggestBox::OnStyleChanged() {
    Input::OnStyleChanged();
    const StyleSnapshot& s = Style();
    itemH_ = s.Number("suggest.item.height", 32.f);
    gapY_ = s.Number("suggest.gap", 4.f);
    panelBg_ = s.ColorOf("suggest.bg", Color::Hex(0xFFFFFFFF));
    panelStroke_ = s.ColorOf("suggest.stroke", Color::Hex(0xFFE0E0E0));
    itemBg_ = s.ColorOf("suggest.item.hover", Color::Hex(0xFFF0F0F0));
    itemText_ = s.ColorOf("suggest.fg", Color::Hex(0xFF1B1B1B));
}

int AutoSuggestBox::ItemAt(const Point& p) const {
    if (!open_ || items_.empty()) return -1;
    float top = rect_.R() + gapY_ + panelPad_;
    float bottom = top + (std::min)((float)items_.size() * itemH_,
                                   itemH_ * 8.f);
    if (p.x < rect_.x || p.x > rect_.R()) return -1;
    if (p.y < top || p.y > bottom) return -1;
    int idx = (int)((p.y - top) / itemH_);
    return idx < 0 ? -1 : (idx >= (int)items_.size() ? -1 : idx);
}

void AutoSuggestBox::CommitItem(int idx) {
    if (idx < 0 || idx >= (int)items_.size()) return;
    std::wstring v = items_[(size_t)idx];
    SetText(v);
    open_ = false;
    hot_ = -1;
    Invalidate();
    if (onItem_) onItem_(v);
}

void AutoSuggestBox::OnChar(wchar_t ch) {
    Input::OnChar(ch);
    open_ = true;
    hot_ = -1;
    if (onQuery_) onQuery_(Text());
    Invalidate();
}

void AutoSuggestBox::OnKeyDown(int vk) {
    if (open_ && !items_.empty()) {
        if (vk == VK_DOWN) {
            hot_ = (hot_ + 1) % (int)items_.size();
            Invalidate();
            return;
        }
        if (vk == VK_UP) {
            hot_ = hot_ <= 0 ? (int)items_.size() - 1 : hot_ - 1;
            Invalidate();
            return;
        }
        if (vk == VK_RETURN) {
            if (hot_ >= 0) { CommitItem(hot_); return; }
            open_ = false;
            Invalidate();
            return;
        }
        if (vk == VK_ESCAPE) { open_ = false; Invalidate(); return; }
    }
    Input::OnKeyDown(vk);
}

void AutoSuggestBox::OnPointerDown(const Point& p) {
    int idx = ItemAt(p);
    if (idx >= 0) { CommitItem(idx); return; }
    if (open_ && !rect_.Contains(p)) { open_ = false; Invalidate(); }
    Input::OnPointerDown(p);
    open_ = true;
    Invalidate();
}

void AutoSuggestBox::OnPointerMove(const Point& p) {
    int idx = ItemAt(p);
    if (idx != hot_) { hot_ = idx; Invalidate(); }
    if (rect_.Contains(p)) Input::OnPointerMove(p);
}

bool AutoSuggestBox::Tick(float dt) {
    bool blink = Input::Tick(dt);
    if (open_ && !HasState(ControlState::Focused)) {
        open_ = false;
        return true;
    }
    return blink;
}

void AutoSuggestBox::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    Input::Paint(renderer, dl, style);
    if (!open_ || items_.empty() || rect_.Empty()) return;

    float visible = (std::min)((float)items_.size() * itemH_, itemH_ * 8.f);
    Rect panel(rect_.x, rect_.R() + gapY_, rect_.w, visible + panelPad_ * 2.f);

    dl.FillRound(panel, 4.f, panelBg_);
    dl.StrokeRound(panel, 4.f, 1.f, panelStroke_);

    dl.PushClip(panel);
    TextSpec spec;
    spec.family = L"Microsoft YaHei UI";
    spec.size = 14.f;
    spec.lineHeight = itemH_;
    for (size_t i = 0; i < items_.size(); ++i) {
        float y = panel.y + panelPad_ + (float)i * itemH_;
        if (y > panel.B()) break;
        Rect row(panel.x + panelPad_, y, panel.w - panelPad_ * 2.f, itemH_);
        if ((int)i == hot_) dl.FillRound(row, 3.f, itemBg_);
        uint32_t h = renderer.AddText(items_[i], spec, row.w);
        Rect b = renderer.TextBounds(h);
        dl.Text(h, Rect(row.x + itemPadX_, detail::CenterY(row, b.h), row.w, b.h), itemText_);
    }
    dl.PopClip();
}

} // namespace xgui
