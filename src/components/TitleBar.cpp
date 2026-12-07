// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/TitleBar.h"

#include "xgui/Shapes.h"

#include "Support.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace xgui {

TitleBar::TitleBar() : Control("titlebar") {
    spec_.size = 12.f;
    spec_.weight = 400;
    subSpec_ = spec_;
    A11y().role = "titlebar";
}

void TitleBar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    fg_ = s.ColorOf("titlebar.fg", Color::Hex(0xFF1B1B1B));
    subFg_ = s.ColorOf("titlebar.sub.fg", Color::Hex(0xFF6E6E6E));
    // 悬停/按下的底色是"叠一层半透明白/黑"，比给死一个灰更耐深色壁纸
    hoverBg_ = s.ColorOf("titlebar.button.hover", Color::Hex(0x0F000000));
    pressBg_ = s.ColorOf("titlebar.button.press", Color::Hex(0x14000000));
    closeHover_ = s.ColorOf("titlebar.close.hover", Color::Hex(0xFFC42B1C));
    closePress_ = s.ColorOf("titlebar.close.press", Color::Hex(0xFFB22A1E));
    closeFg_ = s.ColorOf("titlebar.close.fg", Color::Hex(0xFFFFFFFF));
    h_ = s.Number("titlebar.height", h_);
    btnW_ = s.Number("titlebar.button.width", btnW_);
    iconSize_ = s.Number("titlebar.icon.size", iconSize_);
    glyphSize_ = s.Number("titlebar.glyph.size", glyphSize_);
    spec_.size = s.Number("titlebar.font.size", spec_.size);
    subSpec_.size = (std::max)(10.f, spec_.size - 1.f);
    iconFile_ = s.TextOf("icon.file.regular", L"icons.ttf");
}

Size TitleBar::Measure(const Size& available, Renderer*) {
    // 宽度永远吃满（标题栏是整窗的），高度固定
    return Size{ available.w, (std::min)(h_, available.h > 0.f ? available.h : h_) };
}

void TitleBar::Arrange(const Rect& r) {
    rect_ = r;
    rect_.h = (std::min)(rect_.h, h_);
    LayoutButtons();
}

void TitleBar::LayoutButtons() {
    slots_.clear();
    if (rect_.Empty()) return;

    float x = rect_.R();
    // 从右往左排：关闭、最大化、最小化
    const Button order[] = { Button::Close, Button::Maximize, Button::Minimize };
    for (Button b : order) {
        Rect br(x - btnW_, rect_.y, btnW_, rect_.h);
        slots_.push_back(Slot{ b, br });
        x -= btnW_;
    }
    if (showBack_) {
        Rect br(rect_.x + padL_, rect_.y + (rect_.h - backW_) * 0.5f, backW_, backW_);
        slots_.push_back(Slot{ Button::Back, br });
    }
}

Rect TitleBar::ButtonRect(Button b) const {
    for (const Slot& s : slots_)
        if (s.b == b) return s.r;
    return Rect();
}

TitleBar::Button TitleBar::ButtonAt(const Point& p) const {
    for (const Slot& s : slots_)
        if (s.r.Contains(p)) return s.b;
    return Button::None;
}

bool TitleBar::IsDragArea(const Point& p) const {
    if (!rect_.Contains(p)) return false;
    return ButtonAt(p) == Button::None;
}

void TitleBar::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    pressed_ = ButtonAt(p);
    if (pressed_ != Button::None) SetStateBit(ControlState::Pressed, true);
}

void TitleBar::OnPointerUp(const Point& p) {
    const Button b = pressed_;
    pressed_ = Button::None;
    SetStateBit(ControlState::Pressed, false);
    if (b == Button::None || b != ButtonAt(p)) return;
    if (b == Button::Back) {
        if (onBack_) onBack_();
        return;
    }
    if (onButton_) onButton_(b);
}

void TitleBar::OnPointerMove(const Point& p) {
    if (Disabled()) return;
    const Button b = ButtonAt(p);
    if (b == hot_) return;
    hot_ = b;
    Invalidate();
}

void TitleBar::OnPointerLeave() {
    if (hot_ == Button::None) return;
    hot_ = Button::None;
    Invalidate();
}

void TitleBar::OnActivate() {
    // 键盘激活不做（标题栏没有"当前按钮"的概念），留着接口免得宿主误调
}

void TitleBar::DrawGlyph(DrawList& dl, Button b, const Rect& box, const Color& c) const {
    const float cx = box.CX();
    const float cy = box.CY();
    const float s = glyphSize_ * 0.5f;

    switch (b) {
    case Button::Minimize:
        dl.Line(Point(cx - s, cy), Point(cx + s, cy), 1.f, c);
        break;
    case Button::Maximize:
        dl.StrokeRound(Rect(cx - s, cy - s, s * 2.f, s * 2.f), 1.f, 1.f, c);
        break;
    case Button::Close:
        dl.Line(Point(cx - s, cy - s), Point(cx + s, cy + s), 1.f, c);
        dl.Line(Point(cx + s, cy - s), Point(cx - s, cy + s), 1.f, c);
        break;
    case Button::Back: {
        // chevron 左：两条 45 度短线，比另外三个键的画得深一点才好认
        const float a = glyphSize_ * 0.38f;
        dl.Line(Point(cx + a * 0.8f, cy - a), Point(cx - a * 0.8f, cy), 1.2f, c);
        dl.Line(Point(cx - a * 0.8f, cy), Point(cx + a * 0.8f, cy + a), 1.2f, c);
        break;
    }
    default:
        break;
    }
}

void TitleBar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;

    // 背景不画：标题栏要让 Mica / 壁纸透上来。只有按钮自己有底色。

    // ---- 左：返回键 ----
    float x = rect_.x + padL_;
    for (const Slot& s : slots_) {
        if (s.b != Button::Back) continue;
        const bool hot = (hot_ == Button::Back);
        if (hot || pressed_ == Button::Back) {
            Color bg = hoverBg_;
            if (pressed_ == Button::Back) bg = pressBg_;
            dl.FillRound(s.r, 4.f, bg);
        }
        DrawGlyph(dl, Button::Back, s.r, fg_);
        x = s.r.R() + 4.f;
    }

    // ---- 左：图标 ----
    if (icon_) {
        TextSpec g;
        g.family = renderer.FamilyOfFile(iconFile_);
        if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
        g.size = iconSize_;
        g.align = 1;
        std::wstring ch(1, (wchar_t)icon_);
        uint32_t h = renderer.AddText(ch, g, iconSize_ * 2.f);
        Rect b = renderer.TextBounds(h);
        // 字形实际宽度可能超过 iconSize_（24 网格缩到 16 时 advance 和墨迹都不一样宽），
        // 盒子按 1.4 倍给并居中，否则图标会压到标题上
        const float gw = iconSize_ * 1.4f;
        dl.Text(h, Rect(x, detail::CenterY(rect_, b.h), gw, b.h), fg_);
        x += gw + 8.f;
    }

    // ---- 中：标题（+ 副标题）----
    const float rightLimit = rect_.R() - btnW_ * 3.f - 8.f;
    const float availW = (std::max)(0.f, rightLimit - x);
    if (availW > 8.f) {
        uint32_t th = renderer.AddText(title_, spec_, availW);
        Rect tb = renderer.TextBounds(th);
        dl.Text(th, Rect(x, detail::CenterY(rect_, tb.h), availW, tb.h), fg_);

        if (!subtitle_.empty()) {
            float subX = x + (std::min)(tb.w, availW) + 8.f;
            float subW = (std::max)(0.f, rightLimit - subX);
            if (subW > 16.f) {
                uint32_t sh = renderer.AddText(subtitle_, subSpec_, subW);
                Rect sb = renderer.TextBounds(sh);
                dl.Text(sh, Rect(subX, detail::CenterY(rect_, sb.h), subW, sb.h), subFg_);
            }
        }
    }

    // ---- 右：三个系统键 ----
    for (const Slot& s : slots_) {
        if (s.b == Button::Back) continue;
        const bool isClose = (s.b == Button::Close);
        const bool hot = (hot_ == s.b);
        const bool down = (pressed_ == s.b);

        Color fg = fg_;
        if (isClose && (hot || down)) {
            dl.FillRect(s.r, down ? closePress_ : closeHover_);
            fg = closeFg_;
        } else if (hot || down) {
            dl.FillRect(s.r, down ? pressBg_ : hoverBg_);
        }

        if (isClose) {
            DrawGlyph(dl, Button::Close, s.r, fg);
        } else if (s.b == Button::Maximize) {
            if (maximized_) {
                // 还原：两个错位的小矩形
                const float cx = s.r.CX();
                const float cy = s.r.CY();
                const float q = glyphSize_ * 0.42f;
                dl.StrokeRound(Rect(cx - q - 1.5f, cy - q + 1.5f, q * 2.f, q * 2.f), 1.f, 1.f, fg);
                dl.StrokeRound(Rect(cx - q + 1.5f, cy - q - 1.5f, q * 2.f, q * 2.f), 1.f, 1.f, fg);
            } else {
                DrawGlyph(dl, Button::Maximize, s.r, fg);
            }
        } else {
            DrawGlyph(dl, Button::Minimize, s.r, fg);
        }
    }
}

Rect TitleBar::DamageBounds(const Renderer&) const {
    return rect_;
}

// ============================ AppWindowTitleBar ============================

bool AppWindowTitleBar::ExtendIntoTitleBar(void* hwnd) {
    HWND w = (HWND)hwnd;
    if (!w) return false;
    // 去掉带标题栏的那套样式，只留可拉伸的框
    LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    style |= WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU;
    SetWindowLongPtrW(w, GWL_STYLE, style);
    SetWindowPos(w, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    // 去掉 WS_CAPTION 以后 DWM 就不再给圆角了，得自己把它要回来（Win11 才有，失败就算了）
    using DwmSetFn = HRESULT(WINAPI*)(HWND, DWORD, const void*, DWORD);
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        if (auto set = (DwmSetFn)GetProcAddress(dwm, "DwmSetWindowAttribute")) {
            const int kCornerPreference = 33;   // DWMWA_WINDOW_CORNER_PREFERENCE
            const int kRound = 2;               // DWMWCP_ROUND
            set(w, kCornerPreference, &kRound, sizeof(kRound));
        }
    }
    return true;
}

bool AppWindowTitleBar::HandleNcCalcSize(void* hwnd, int wParam, void* lParam, bool customFrame) {
    if (!customFrame || wParam != TRUE || !lParam) return false;
    HWND w = (HWND)hwnd;
    auto* params = (NCCALCSIZE_PARAMS*)lParam;

    // 让 DefWindowProc 先把标准非客户区算一遍（这样最大化时不会盖住任务栏）
    RECT before = params->rgrc[0];
    DefWindowProcW(w, WM_NCCALCSIZE, (WPARAM)wParam, (LPARAM)lParam);
    RECT after = params->rgrc[0];

    const bool maximized = IsZoomed(w) != FALSE;
    if (maximized) {
        // 最大化时把边框补回来，否则内容会溢出到屏幕外
        params->rgrc[0] = after;
        const int b = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
        params->rgrc[0].left += b;
        params->rgrc[0].right -= b;
        params->rgrc[0].top += b;
        params->rgrc[0].bottom -= b;
    } else {
        // 普通态：去掉标题栏那一截，客户区顶到窗口顶
        params->rgrc[0] = before;
        const int b = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
        params->rgrc[0].left += b;
        params->rgrc[0].right -= b;
        params->rgrc[0].bottom -= b;
    }
    return true;
}

} // namespace xgui
