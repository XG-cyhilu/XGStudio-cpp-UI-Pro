// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// M3 组件画廊：八件地基组件同屏，用来目视验收 token 与量字是否靠谱。

#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"
#include "xgui/IconSet.h"

#include "xgui/components/Avatar.h"
#include "xgui/components/Badge.h"
#include "xgui/components/Divider.h"
#include "xgui/components/Icon.h"
#include "xgui/components/Skeleton.h"
#include "xgui/components/Spinner.h"
#include "xgui/components/Tag.h"
#include "xgui/components/Text.h"

#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <vector>

using namespace xgui;

namespace {

struct Gallery {
    Renderer r;
    DrawList dl;
    Theme theme;
    std::vector<std::unique_ptr<Control>> owned;
    std::vector<Control*> all;
    int hot = -1;
    bool tracking = false;
    Rect client;
};

Gallery g;
IconSet g_icons;
bool g_hasIcons = false;

const Color kBg = Color::Hex(0xFFF3F3F3);
const Color kSection = Color::Hex(0xFF6B6B6B);

template <typename T>
T* Add(T* c) {
    g.owned.emplace_back(c);
    c->AttachTheme(&g.theme);
    g.all.push_back(c);
    return c;
}

Text* Section(const wchar_t* title) {
    auto* t = Add(new Text());
    t->SetText(title);
    TextSpec s = t->Spec();
    s.size = 12.f;
    s.weight = 600;
    t->SetSpec(s);
    return t;
}

// 按可用宽度量一次，返回高度
float Layout(Control* c, float x, float y, float availW, float fixedH = -1.f) {
    Size want = c->Measure(Size{ availW, 1e6f }, &g.r);
    Size got{ (std::min)(want.w, availW), fixedH > 0.f ? fixedH : want.h };
    c->Arrange(Rect(x, y, got.w, got.h));
    return got.h;
}

void Build() {
    float L = 40.f, W = g.client.w - 80.f, y = 36.f;

    // ---- Text ----
    auto* s1 = Section(L"Text");
    Layout(s1, L, y, W); y += 18.f;

    auto* t1 = Add(new Text());
    t1->SetText(L"正文 14 / Regular —— The quick brown fox 跳到懒狗身上");
    Layout(t1, L, y, W); y += 26.f;

    auto* t2 = Add(new Text());
    t2->SetText(L"次要文本 14 / Secondary");
    t2->SetSecondary(true);
    Layout(t2, L, y, W); y += 24.f;

    auto* t3 = Add(new Text());
    t3->SetText(L"禁用文本 14 / Disabled");
    t3->SetStateBit(ControlState::Disabled, true);
    Layout(t3, L, y, W); y += 30.f;

    // ---- Icon ----
    auto* s2 = Section(L"Icon（Fluent 官方图标：Regular / Filled 两套）");
    Layout(s2, L, y, W); y += 24.f;

    const wchar_t* iconNames[] = { L"add_24_regular", L"dismiss_24_regular", L"search_24_regular",
                                   L"delete_24_regular", L"settings_24_regular",
                                   L"star_24_regular" };
    for (bool filled : { false, true }) {
        float x = L;
        for (const wchar_t* name : iconNames) {
            uint32_t cp = 0xE710;
            g_icons.Glyph(name, &cp, filled);
            auto* ic = Add(new Icon());
            ic->SetGlyph(cp);
            ic->SetFilled(filled);
            Size want = ic->Measure(Size{ 40.f, 40.f }, &g.r);
            ic->Arrange(Rect(x, y, want.w, want.h));
            x += want.w + 16.f;
        }
        if (!filled) {
            for (float px : { 16.f, 20.f, 24.f }) {
                uint32_t cp = 0xE721;
                g_icons.Glyph(L"search_24_regular", &cp);
                auto* ic = Add(new Icon());
                ic->SetGlyph(cp);
                ic->SetSize(px);
                Size want = ic->Measure(Size{ 40.f, 40.f }, &g.r);
                ic->Arrange(Rect(x, y + (24.f - want.h), want.w, want.h));
                x += want.w + 16.f;
            }
        }
        y += 40.f;
    }
    float x = L;

    // ---- Badge ----
    auto* s3 = Section(L"Badge");
    Layout(s3, L, y, W); y += 22.f;

    x = L;
    auto* b0 = Add(new Badge());
    Layout(b0, x, y, 40.f); x += b0->Bounds().w + 12.f;
    for (const wchar_t* c : { L"3", L"99+", L"New" }) {
        auto* b = Add(new Badge());
        b->SetContent(c);
        Layout(b, x, y, 80.f);
        x += b->Bounds().w + 12.f;
    }
    y += 30.f;

    // ---- Tag ----
    auto* s4 = Section(L"Tag（鼠标悬停看底色，选中走 Selected 位）");
    Layout(s4, L, y, W); y += 22.f;

    x = L;
    auto* tag1 = Add(new Tag());
    tag1->SetText(L"设计");
    Layout(tag1, x, y, 200.f); x += tag1->Bounds().w + 10.f;

    auto* tag2 = Add(new Tag());
    tag2->SetText(L"可关闭");
    tag2->SetDismissible(true);
    Layout(tag2, x, y, 200.f); x += tag2->Bounds().w + 10.f;

    auto* tag3 = Add(new Tag());
    tag3->SetText(L"已选中");
    tag3->SetStateBit(ControlState::Selected, true);
    Layout(tag3, x, y, 200.f); x += tag3->Bounds().w + 10.f;

    auto* tag4 = Add(new Tag());
    tag4->SetText(L"长一点的标签");
    tag4->SetDismissible(true);
    Layout(tag4, x, y, 200.f);
    y += 34.f;

    // ---- Divider ----
    auto* s5 = Section(L"Divider");
    Layout(s5, L, y, W); y += 20.f;
    auto* d1 = Add(new Divider());
    Layout(d1, L, y, W); y += 16.f;
    auto* d2 = Add(new Divider());
    d2->SetOrientation(Orientation::Vertical);
    d2->Arrange(Rect(L + 200.f, y, 1.f, 28.f));
    auto* dtext = Add(new Text());
    dtext->SetText(L"竖分割线旁边的说明文字");
    dtext->SetSecondary(true);
    Layout(dtext, L + 216.f, y, 400.f, 28.f);
    y += 36.f;

    // ---- Avatar ----
    auto* s6 = Section(L"Avatar（缩写位；位图头像等 DrawList 支持位图再补）");
    Layout(s6, L, y, W); y += 22.f;

    x = L;
    const wchar_t* names[] = { L"XG", L"CY", L"UI", L"Pro" };
    for (int i = 0; i < 4; ++i) {
        auto* av = Add(new Avatar());
        av->SetInitials(names[i]);
        if (i == 1) av->SetCircle(false);
        if (i == 2) av->SetColor(Color::Hex(0xFF7A3E9D));
        Size want = av->Measure(Size{ 64.f, 64.f }, &g.r);
        float size = i == 3 ? 28.f : want.w;
        av->Arrange(Rect(x, y + (32.f - size), size, size));
        x += size + 12.f;
    }
    y += 44.f;

    // ---- Skeleton ----
    auto* s7 = Section(L"Skeleton（呼吸）");
    Layout(s7, L, y, W); y += 22.f;
    auto* sk1 = Add(new Skeleton());
    sk1->SetHeight(14.f);
    Layout(sk1, L, y, W * 0.55f); y += 22.f;
    auto* sk2 = Add(new Skeleton());
    sk2->SetHeight(14.f);
    Layout(sk2, L, y, W * 0.35f); y += 22.f;
    auto* sk3 = Add(new Skeleton());
    sk3->SetHeight(14.f);
    sk3->SetShimmer(false);
    Layout(sk3, L, y, W * 0.7f); y += 30.f;

    // ---- Spinner ----
    auto* s8 = Section(L"Spinner");
    Layout(s8, L, y, W); y += 22.f;
    x = L;
    for (float px : { 16.f, 20.f, 28.f }) {
        auto* sp = Add(new Spinner());
        sp->SetSize(px);
        Size want = sp->Measure(Size{ 48.f, 48.f }, &g.r);
        sp->Arrange(Rect(x, y, want.w, want.h));
        x += 48.f;
    }
    y += 44.f;

    auto* foot = Add(new Text());
    foot->SetText(L"M3 / 2026-12-04 —— 一切数值来自 token：预设 < XML < 代码声明");
    foot->SetSecondary(true);
    Layout(foot, L, g.client.h - 40.f, W);
}

void Paint(const Rect& dirty) {
    g.dl.Reset();
    g.dl.FillRect(g.client, kBg);
    for (Control* c : g.all) c->Paint(g.r, g.dl, c->Style());
    g.r.Draw(g.dl, dirty);
    g.r.Present();
}

void Hover(int idx) {
    if (idx == g.hot) return;
    Rect damage;
    if (g.hot >= 0 && g.hot < (int)g.all.size()) damage = g.all[g.hot]->Bounds().Inflate(4.f);
    g.hot = idx;
    if (idx >= 0 && idx < (int)g.all.size()) damage = damage.Union(g.all[idx]->Bounds().Inflate(4.f));
    for (size_t i = 0; i < g.all.size(); ++i)
        g.all[i]->SetStateBit(ControlState::Hovered, (int)i == idx);
    if (!damage.Empty()) Paint(damage);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && g.r.Ready()) {
            RECT rc; GetClientRect(hwnd, &rc);
            g.r.Resize((int)(rc.right - rc.left), (int)(rc.bottom - rc.top), g.r.Dpi());
            g.client = g.r.ClientRect();
            Paint(g.client);
        }
        return 0;
    case WM_MOUSEMOVE: {
        Point p((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
        int hit = -1;
        // 只有 Tag 定义了悬停反馈，其余组件不受影响
        for (size_t i = 0; i < g.all.size(); ++i) {
            auto* tag = dynamic_cast<Tag*>(g.all[i]);
            if (tag && tag->Bounds().Contains(p)) { hit = (int)i; break; }
        }
        Hover(hit);
        if (!g.tracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            g.tracking = true;
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g.tracking = false;
        Hover(-1);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) PostQuitMessage(0);
        if (wp == VK_F12) g.r.SavePng(L"gallery.png");
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"XGUIGalleryWnd";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, wc.lpszClassName, L"XGStudio UI Pro · M3",
                                WS_OVERLAPPEDWINDOW, 120, 50, 1100, 800, nullptr, nullptr, inst,
                                nullptr);
    if (!hwnd) return 1;
    if (!g.r.InitWindow(hwnd, true)) {
        MessageBoxW(hwnd, L"渲染器初始化失败（详细原因见 xgui.log）", L"XGStudio", MB_ICONERROR);
        return 2;
    }
    g.client = g.r.ClientRect();

    // 官方 Fluent 图标字体：exe 旁边放 icons.ttf / icons.json 即可，不依赖系统装没装
    if (g.r.LoadFontFile(L"icons.ttf")) g_hasIcons = g_icons.LoadJson(L"icons.json");
    // Filled 那一套是独立字体文件，族名也不同，两套可以同时挂
    g.r.LoadFontFile(L"icons-filled.ttf");
    g_icons.LoadJsonFilled(L"icons-filled.json");

    ApplyFluent2(g.theme);
    std::string xmlErr;
    if (!g.theme.LoadXmlFile(L"theme.xml", &xmlErr) && !xmlErr.empty())
        OutputDebugStringW(L"theme.xml 未加载\n");

    Build();
    Paint(g.client);
    ShowWindow(hwnd, SW_SHOW);

    auto last = std::chrono::steady_clock::now();
    bool running = true;
    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running = false; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        Rect tickDamage;
        for (Control* c : g.all)
            if (c->Tick(dt)) tickDamage = tickDamage.Union(c->Bounds().Inflate(2.f));
        if (!tickDamage.Empty()) Paint(tickDamage);

        MsgWaitForMultipleObjects(0, nullptr, FALSE, tickDamage.Empty() ? 32 : 8, QS_ALLINPUT);
    }

    CoUninitialize();
    return 0;
}
