// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Input.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>

namespace xgui {

namespace {

// 词字符：ASCII 字母数字下划线算一个词；CJK 按"一个字一个词"处理，
// 否则双击中文会一口气选中整句，操作手感很差。
bool IsWordChar(wchar_t c) {
    if (c >= 0x2E80) return false;
    if (c == L'_' || c == L'\'' ) return true;
    return std::iswalnum(c) != 0;
}

bool CtrlDown() { return (GetKeyState(VK_CONTROL) & 0x8000) != 0; }
bool ShiftDown() { return (GetKeyState(VK_SHIFT) & 0x8000) != 0; }

std::wstring ClipboardRead() {
    std::wstring out;
    if (!OpenClipboard(nullptr)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* p = (const wchar_t*)GlobalLock(h)) {
            out.assign(p);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

void ClipboardWrite(const std::wstring& s) {
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    size_t bytes = (s.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        if (void* p = GlobalLock(g)) {
            memcpy(p, s.c_str(), bytes);
            GlobalUnlock(g);
            SetClipboardData(CF_UNICODETEXT, g);   // 交出去后不能再动 g
        }
    }
    CloseClipboard();
}

} // namespace

Input::Input(const char* name) : Control(name) {
    SetElevationMotion(0.f);
    A11y().role = "textbox";
}

// ---------------------------------------------------------------- 内容

void Input::SetText(const std::wstring& t) {
    text_ = t;
    caret_ = (int)text_.size();
    anchor_ = caret_;
    scrollX_ = 0.f;
    handle_ = 0xFFFFFFFFu;
    blinkT_ = 0.f;
    blinkOn_ = true;
    NotifyChange();
}

void Input::NotifyChange() {
    Invalidate();
    if (onChange_) onChange_(text_);
}

void Input::SelectAll() {
    anchor_ = 0;
    caret_ = (int)text_.size();
    scrollX_ = 0.f;
}

void Input::SetCaret(int index, bool extend) {
    int len = (int)text_.size();
    caret_ = (std::max)(0, (std::min)(index, len));
    if (!extend) anchor_ = caret_;
    blinkT_ = 0.f;
    blinkOn_ = true;
}

void Input::SetComposition(const std::wstring& s) {
    composition_ = s;
    blinkT_ = 0.f;
    blinkOn_ = true;
}

void Input::CommitText(const std::wstring& s) {
    composition_.clear();
    InsertText(s);
}

// ---------------------------------------------------------------- 编辑

std::wstring Input::DisplayText() const {
    if (!password_) return text_;
    return std::wstring(text_.size(), L'\u2022');
}

bool Input::DeleteSelection() {
    if (!HasSelection()) return false;
    int a = SelStart(), b = SelEnd();
    text_.erase((size_t)a, (size_t)(b - a));
    caret_ = a;
    anchor_ = a;
    handle_ = 0xFFFFFFFFu;
    return true;
}

void Input::InsertText(const std::wstring& s) {
    if (s.empty()) return;
    if (HasState(ControlState::Disabled)) return;
    DeleteSelection();
    std::wstring add = s;
    if (maxLen_ > 0) {
        int room = maxLen_ - (int)text_.size();
        if (room <= 0) return;
        if ((int)add.size() > room) add.resize((size_t)room);
    }
    text_.insert((size_t)caret_, add);
    caret_ += (int)add.size();
    anchor_ = caret_;
    handle_ = 0xFFFFFFFFu;
    blinkT_ = 0.f;
    blinkOn_ = true;
    NotifyChange();
}

void Input::DeleteBackward(bool byWord) {
    if (DeleteSelection()) { NotifyChange(); return; }
    if (caret_ <= 0) return;
    if (byWord) {
        int i = caret_;
        while (i > 0 && !IsWordChar(text_[i - 1])) --i;
        while (i > 0 && IsWordChar(text_[i - 1])) --i;
        text_.erase((size_t)i, (size_t)(caret_ - i));
        caret_ = i;
    } else {
        text_.erase((size_t)(caret_ - 1), 1);
        --caret_;
    }
    anchor_ = caret_;
    handle_ = 0xFFFFFFFFu;
    NotifyChange();
}

void Input::DeleteForward(bool byWord) {
    if (DeleteSelection()) { NotifyChange(); return; }
    int len = (int)text_.size();
    if (caret_ >= len) return;
    if (byWord) {
        int i = caret_;
        while (i < len && !IsWordChar(text_[i])) ++i;
        while (i < len && IsWordChar(text_[i])) ++i;
        text_.erase((size_t)caret_, (size_t)(i - caret_));
    } else {
        text_.erase((size_t)caret_, 1);
    }
    anchor_ = caret_;
    handle_ = 0xFFFFFFFFu;
    NotifyChange();
}

void Input::MoveCaretBy(int delta, bool extend, bool byWord) {
    int len = (int)text_.size();
    int i = caret_ + delta;
    if (byWord && delta != 0) {
        int dir = delta < 0 ? -1 : 1;
        if (dir < 0) {
            while (i > 0 && !IsWordChar(text_[i - 1])) --i;   // 先跳过空白/标点
            while (i > 0 && IsWordChar(text_[i - 1])) --i;    // 再跳过整词
        } else {
            while (i < len && !IsWordChar(text_[i])) ++i;
            while (i < len && IsWordChar(text_[i])) ++i;
        }
    }
    caret_ = (std::max)(0, (std::min)(i, len));
    if (!extend) anchor_ = caret_;
    blinkT_ = 0.f;
    blinkOn_ = true;
}

void Input::CopyToClipboard(bool cut) {
    if (!HasSelection()) return;
    int a = SelStart(), b = SelEnd();
    ClipboardWrite(text_.substr((size_t)a, (size_t)(b - a)));
    if (cut) {
        DeleteSelection();
        NotifyChange();
    }
}

void Input::PasteFromClipboard() {
    std::wstring s = ClipboardRead();
    if (s.empty()) return;
    // 单行框：换行/制表符一律变成空格
    for (wchar_t& c : s)
        if (c == L'\r' || c == L'\n' || c == L'\t') c = L' ';
    InsertText(s);
}

// ---------------------------------------------------------------- 测量/布局

void Input::UpdateTextArea() {
    float lx = padX_ + LeadingPad();
    float rx = padX_ + TrailingPad();
    float w = rect_.w - lx - rx;
    textArea_ = Rect(rect_.x + lx, rect_.y + padY_, w > 0.f ? w : 0.f, rect_.h - padY_ * 2.f);
}

Size Input::Measure(const Size& available, Renderer* renderer) {
    if (renderer) renderer_ = renderer;
    float h = lineH_ + padY_ * 2.f;
    return Size{ (std::min)(available.w, 320.f), (std::min)(available.h, h) };
}

Rect Input::DamageBounds(const Renderer& renderer) const {
    (void)renderer;
    return rect_.Inflate(2.f);
}

void Input::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    bg_ = s.ColorOf("input.bg", Color::Hex(0xFFFFFFFF));
    bgHover_ = s.ColorOf("input.bg.hover", Color::Hex(0xFFF5F5F5));
    bgFocus_ = s.ColorOf("input.bg.focus", Color::Hex(0xFFFFFFFF));
    bgDisabled_ = s.ColorOf("input.bg.disabled", Color::Hex(0xFFF0F0F0));
    stroke_ = s.ColorOf("input.stroke", Color::Hex(0xFFD1D1D1));
    strokeHover_ = s.ColorOf("input.stroke.hover", Color::Hex(0xFFBDBDBD));
    strokeFocus_ = s.ColorOf("input.stroke.focus", Color::Hex(0xFFD1D1D1));
    strokeDisabled_ = s.ColorOf("input.stroke.disabled", Color::Hex(0xFFE5E5E5));
    fg_ = s.ColorOf("input.fg", Color::Hex(0xFF1B1B1B));
    fgPlaceholder_ = s.ColorOf("input.fg.placeholder", Color::Hex(0xFF707070));
    fgDisabled_ = s.ColorOf("input.fg.disabled", Color::Hex(0xFFBDBDBD));
    accent_ = s.ColorOf("input.accent", Color::Hex(0xFF0F6CBD));
    selColor_ = s.ColorOf("input.sel", Color::Hex(0x330F6CBD));
    caretColor_ = s.ColorOf("input.caret", Color::Hex(0xFF1B1B1B));
    padX_ = s.Number("input.padX", 10.f);
    padY_ = s.Number("input.padY", 6.f);
    radius_ = s.Number("input.radius", 4.f);
    lineH_ = s.Number("input.line", 20.f);
    fontSize_ = s.Number("input.font.size", 14.f);
    underlineW_ = s.Number("input.underline", 2.f);
    family_ = s.TextOf("input.font.family", L"Microsoft YaHei UI");
    handle_ = 0xFFFFFFFFu;
    UpdateTextArea();
}

uint32_t Input::EnsureLayout(Renderer& renderer) {
    std::wstring disp = DisplayText();
    if (handle_ != 0xFFFFFFFFu && disp == handleText_) return handle_;
    TextSpec spec;
    spec.family = family_;
    spec.size = fontSize_;
    spec.weight = 400;
    spec.lineHeight = lineH_;
    spec.align = 0;
    handle_ = renderer.AddText(disp, spec, 1e6f);
    handleText_ = std::move(disp);
    handleWidth_ = renderer.TextBounds(handle_).w;
    return handle_;
}

float Input::CaretLocalX(Renderer& renderer) const {
    if (handle_ == 0xFFFFFFFFu) return 0.f;
    return renderer.TextCaretX(handle_, caret_);
}

void Input::ScrollToCaret(Renderer& renderer) {
    float cx = CaretLocalX(renderer);
    float w = textArea_.w;
    if (cx - scrollX_ > w - 2.f) scrollX_ = cx - w + 2.f;
    if (cx - scrollX_ < 0.f) scrollX_ = cx;
    if (scrollX_ < 0.f) scrollX_ = 0.f;
    // 文本比区域短时不要留滚动偏移，否则光标会飘
    if (handleWidth_ <= w) scrollX_ = 0.f;
}

// ---------------------------------------------------------------- 指针

void Input::OnPointerDown(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    UpdateTextArea();
    if (renderer_) EnsureLayout(*renderer_);

    uint64_t now = GetTickCount64();
    float dx = p.x - lastClickPos_.x, dy = p.y - lastClickPos_.y;
    if (now - lastClickMs_ < 500 && dx * dx + dy * dy < 16.f) {
        ++clickCount_;
    } else {
        clickCount_ = 1;
    }
    lastClickMs_ = now;
    lastClickPos_ = p;

    int idx = renderer_ ? renderer_->TextIndexAt(handle_, p.x - textArea_.x - scrollX_)
                        : (int)text_.size();
    if (clickCount_ >= 3) {
        SelectAll();
    } else if (clickCount_ == 2) {
        // 双击选词
        int len = (int)text_.size();
        int a = idx, b = idx;
        while (a > 0 && IsWordChar(text_[a - 1])) --a;
        while (b < len && IsWordChar(text_[b])) ++b;
        if (a == b) { a = (std::max)(0, idx - 1); b = (std::min)(len, idx + 1); }
        anchor_ = a;
        caret_ = b;
    } else {
        caret_ = idx;
        anchor_ = idx;
        dragging_ = true;
        dragArmed_ = false;
        dragStartPos_ = p;
        dragStartIdx_ = idx;
    }
    scrollX_ = 0.f;
    if (renderer_) ScrollToCaret(*renderer_);
    blinkT_ = 0.f;
    blinkOn_ = true;
    Invalidate();
}

void Input::OnPointerMove(const Point& p) {
    if (!dragging_ || !renderer_) return;
    if (!dragArmed_) {
        float dx = p.x - dragStartPos_.x, dy = p.y - dragStartPos_.y;
        if (dx * dx + dy * dy < 9.f) return;   // 3px 以内当点击，不出选区
        dragArmed_ = true;
        anchor_ = dragStartIdx_;
    }
    int idx = renderer_->TextIndexAt(handle_, p.x - textArea_.x - scrollX_);
    if (idx == caret_) return;
    caret_ = idx;
    ScrollToCaret(*renderer_);
    Invalidate();
}

void Input::OnPointerUp(const Point&) {
    dragging_ = false;
    dragArmed_ = false;
    if (onCommit_) onCommit_(text_);
}

// ---------------------------------------------------------------- 键盘

void Input::OnKeyDown(int vk) {
    if (HasState(ControlState::Disabled)) return;
    bool ctrl = CtrlDown();
    bool shift = ShiftDown();

    switch (vk) {
    case VK_LEFT:  MoveCaretBy(-1, shift, ctrl); return;
    case VK_RIGHT: MoveCaretBy(+1, shift, ctrl); return;
    case VK_HOME:
        caret_ = 0;
        if (!shift) anchor_ = 0;
        blinkT_ = 0.f; blinkOn_ = true;
        return;
    case VK_END:
        caret_ = (int)text_.size();
        if (!shift) anchor_ = caret_;
        blinkT_ = 0.f; blinkOn_ = true;
        return;
    case VK_BACK: DeleteBackward(ctrl); return;
    case VK_DELETE: DeleteForward(ctrl); return;
    case VK_RETURN:
        if (onSubmit_) onSubmit_(text_);
        return;
    case 'A':
        if (ctrl) { SelectAll(); blinkT_ = 0.f; blinkOn_ = true; }
        return;
    case 'C':
        if (ctrl) { CopyToClipboard(false); }
        return;
    case 'X':
        if (ctrl) { CopyToClipboard(true); }
        return;
    case 'V':
        if (ctrl) { PasteFromClipboard(); }
        return;
    case VK_ESCAPE:
        return;
    default:
        return;
    }
}

void Input::OnChar(wchar_t ch) {
    if (HasState(ControlState::Disabled)) return;
    if (ch < 32 || ch == 127) return;   // 控制字符不落库
    InsertText(std::wstring(1, ch));
}

bool Input::Tick(float dt) {
    bool moved = false;
    const float wantFocus = HasState(ControlState::Focused) ? 1.f : 0.f;
    if (focusM_.Target() != wantFocus) focusM_.Set(wantFocus, 0.18f, curves::decelerateMin);
    if (focusM_.Tick(dt)) moved = true;

    if (!HasState(ControlState::Focused)) {
        if (!blinkOn_) { blinkOn_ = true; moved = true; }
        return moved;
    }
    if (Composing()) return moved;      // 组字期间光标常亮，闪烁反而干扰
    bool was = blinkOn_;
    blinkT_ += dt;
    if (blinkT_ >= 0.5f) {
        blinkT_ = 0.f;
        blinkOn_ = !blinkOn_;
    }
    if (blinkOn_ != was) moved = true;
    return moved;
}

// ---------------------------------------------------------------- 绘制

void Input::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;
    renderer_ = &renderer;
    UpdateTextArea();

    bool dis = HasState(ControlState::Disabled);
    bool foc = HasState(ControlState::Focused);
    float foT = dis ? 0.f : focusM_.Value();

    float hovT = dis ? 0.f : HoverT();
    Color bg = dis ? bgDisabled_ : Blend(bg_, bgHover_, bgHover_, hovT, 0.f).Mix(bgFocus_, foT);
    Color st = dis ? strokeDisabled_ : Blend(stroke_, strokeHover_, strokeHover_, hovT, 0.f).Mix(strokeFocus_, foT);

    dl.FillRound(rect_, radius_, bg);
    dl.StrokeRound(rect_, radius_, 1.f, st);
    if (foT > 0.01f && !dis) {
        // 底部 accent 线从中心向两端展开，撤焦时反向收回
        float inset = radius_;
        float fullW = (std::max)(0.f, rect_.w - inset * 2.f);
        float w = fullW * foT;
        dl.FillRect(Rect(rect_.x + (rect_.w - w) * 0.5f, rect_.y + rect_.h - underlineW_, w, underlineW_),
                    accent_.WithAlpha(accent_.a * foT));
    }

    uint32_t h = EnsureLayout(renderer);
    float textX = textArea_.x + scrollX_;
    float textY = textArea_.y + (textArea_.h - lineH_) * 0.5f;

    dl.PushClip(Rect(textArea_.x, textArea_.y, textArea_.w, textArea_.h));

    // 选区在文字下面
    if (HasSelection() && !dis) {
        float x0 = renderer.TextCaretX(h, SelStart());
        float x1 = renderer.TextCaretX(h, SelEnd());
        if (x0 >= scrollX_ && x0 < scrollX_ + textArea_.w + 4.f)
            dl.FillRect(Rect(textX + x0, textY, (std::max)(1.f, x1 - x0), lineH_), selColor_);
    }

    if (text_.empty() && !Composing()) {
        TextSpec spec;
        spec.family = family_;
        spec.size = fontSize_;
        spec.weight = 400;
        spec.lineHeight = lineH_;
        uint32_t ph = renderer.AddText(placeholder_, spec, 1e6f);
        dl.Text(ph, Rect(textArea_.x, textY, textArea_.w, lineH_), fgPlaceholder_);
    } else {
        dl.Text(h, Rect(textX, textY, textArea_.w, lineH_), dis ? fgDisabled_ : fg_);
    }

    // IME 组字串：画在光标处，底下一条细线
    if (Composing()) {
        float cx = renderer.TextCaretX(h, caret_);
        TextSpec spec;
        spec.family = family_;
        spec.size = fontSize_;
        spec.weight = 400;
        spec.lineHeight = lineH_;
        uint32_t ch = renderer.AddText(composition_, spec, 1e6f);
        Rect cb = renderer.TextBounds(ch);
        dl.Text(ch, Rect(textX + cx, textY, cb.w, lineH_), fg_);
        dl.FillRect(Rect(textX + cx, textY + lineH_ - 1.f, cb.w, 1.f), accent_);
    } else if (foc && blinkOn_ && !dis) {
        float cx = renderer.TextCaretX(h, caret_);
        dl.FillRect(Rect(textX + cx, textY, 1.f, lineH_), caretColor_);
    }

    dl.PopClip();

    // 供宿主定位 IME 候选窗：客户区坐标
    float cx = renderer.TextCaretX(h, caret_);
    caretRect_ = Rect(textX + cx - scrollX_, textY, 1.f, lineH_);
}

} // namespace xgui
