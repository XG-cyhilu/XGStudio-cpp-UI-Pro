// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 演示程序：卡片网格 + 悬停抬升（高度动画）+ 脏区重绘。

#include "xgui/Renderer.h"

#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace xgui;

namespace {

const Color kBg = Color::Hex(0xFFF5F5F7);
const Color kSurface = Color::Hex(0xFFFFFFFF);
const Color kText = Color::Hex(0xFF1B1B1F);
const Color kTextSecondary = Color::Hex(0xFF616161);
const Color kAccent = Color::Hex(0xFF0F6CBD);
const Color kBorder = Color::Hex(0xFFE4E4E4);

struct Card {
    Rect rect;
    float level = 0.f;       // 当前高度 0..2
    float target = 0.f;
    uint32_t title = 0;
    uint32_t body = 0;
};

struct App {
    Renderer r;
    DrawList dl;
    std::vector<Card> cards;
    uint32_t sh[3] = {};
    int hot = -1;
    float dpi = 96.f;
    bool anim = false;
    std::wstring title = L"XGStudio UI Pro";
};

App g;

void BuildCards() {
    g.cards.clear();
    const Rect client = g.r.ClientRect();
    float margin = 24.f;
    int cols = 3;
    float gap = 16.f;
    float cw = (client.w - margin * 2.f - gap * (cols - 1)) / cols;
    float ch = 172.f;
    TextSpec ts; ts.size = 15.f; ts.weight = 600;
    TextSpec bs; bs.size = 13.f;

    int count = 12;
    for (int i = 0; i < count; ++i) {
        int col = i % cols, row = i / cols;
        float x = margin + col * (cw + gap);
        float y = 72.f + row * (ch + gap);
        Card c;
        c.rect = Rect(x, y, cw, ch);
        c.title = g.r.AddText(L"卡片 " + std::to_wstring(i + 1), ts, cw - 32.f);
        c.body = g.r.AddText(L"高度由使用者定义，悬停 +1、按下 -1。", bs, cw - 32.f);
        g.cards.push_back(c);
    }
}

void PaintCard(const Card& c, float level) {
    float lift = level * 6.f;                    // 抬升位移
    Rect rc = c.rect;
    rc.y -= lift;
    uint32_t sid = g.sh[level <= 0.5f ? 0 : (level <= 1.5f ? 1 : 2)];
    g.dl.Shadow(rc, 6.f, sid, 1.f);
    g.dl.FillRound(rc, 6.f, kSurface);
    g.dl.Text(c.title, Rect(rc.x + 16.f, rc.y + 16.f, rc.w - 32.f, 22.f), kText);
    g.dl.Text(c.body, Rect(rc.x + 16.f, rc.y + 44.f, rc.w - 32.f, 60.f), kTextSecondary);
    g.dl.Line(Point(rc.x + 16.f, rc.y + 120.5f), Point(rc.R() - 16.f, rc.y + 120.5f), 1.f, kBorder);
    g.dl.FillRound(Rect(rc.x + 16.f, rc.y + 134.f, 72.f, 26.f), 2.f, kAccent);
}

void Paint(const Rect& dirty) {
    g.dl.Reset();
    const Rect client = g.r.ClientRect();
    g.dl.FillRect(client, kBg);

    for (const Card& c : g.cards) {
        if (!c.rect.Intersects(dirty)) continue;
        PaintCard(c, c.level);
    }
    g.r.Draw(g.dl, dirty);
    g.r.Present();
}

Rect DamageAll() { return g.r.ClientRect(); }

void Relayout() {
    g.r.InvalidateAll();
    BuildCards();
    g.dl.Reset();
    Paint(DamageAll());
}

void OnHover(int idx) {
    if (idx == g.hot) return;
    Rect damage;
    if (g.hot >= 0) damage = g.cards[g.hot].rect.Inflate(24.f);
    g.hot = idx;
    for (Card& c : g.cards) c.target = 0.f;
    if (idx >= 0) {
        g.cards[idx].target = 1.f;
        damage = damage.Union(g.cards[idx].rect.Inflate(24.f));
    }
    g.anim = true;
    Paint(damage);
    g.r.Present();
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            RECT rc; GetClientRect(hwnd, &rc);
            g.r.Resize((int)(rc.right - rc.left), (int)(rc.bottom - rc.top), g.dpi);
            BuildCards();
            g.r.InvalidateAll();
            Paint(DamageAll());
        }
        return 0;
    case WM_DPICHANGED: {
        g.dpi = (float)HIWORD(wp);
        RECT* sug = (RECT*)lp;
        SetWindowPos(hwnd, nullptr, sug->left, sug->top, sug->right - sug->left,
                     sug->bottom - sug->top, SWP_NOZORDER | SWP_NOACTIVATE);
        RECT rc; GetClientRect(hwnd, &rc);
        g.r.Resize((int)(rc.right - rc.left), (int)(rc.bottom - rc.top), g.dpi);
        BuildCards();
        Paint(DamageAll());
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        float scale = g.r.Scale();
        Point dp(p.x / scale, p.y / scale);
        int hit = -1;
        for (size_t i = 0; i < g.cards.size(); ++i)
            if (g.cards[i].rect.Contains(dp)) hit = (int)i;
        if (hit != g.hot) OnHover(hit);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) PostQuitMessage(0);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSEXW wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"XGUIDemoWnd";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, wc.lpszClassName, L"XGStudio UI Pro",
                                WS_OVERLAPPEDWINDOW, 120, 80, 1100, 760, nullptr, nullptr,
                                inst, nullptr);
    if (!hwnd) return 1;

    if (!g.r.InitWindow(hwnd, true)) {
        MessageBoxW(hwnd, L"渲染器初始化失败（需要 D3D11 / DirectComposition）", L"XGStudio", MB_ICONERROR);
        return 2;
    }
    g.dpi = g.r.Dpi();

    ShadowSpec s1;
    s1.count = 1;
    s1.layers[0] = { 4.f, 0.f, 1.f, Color::Black(0.12f) };
    ShadowSpec s2;
    s2.count = 2;
    s2.layers[0] = { 6.f, 0.f, 2.f, Color::Black(0.16f) };
    s2.layers[1] = { 22.f, 0.f, 8.f, Color::Black(0.12f) };
    ShadowSpec s0;
    s0.count = 1;
    s0.layers[0] = { 2.f, 0.f, 1.f, Color::Black(0.08f) };
    g.sh[0] = g.r.AddShadow(s0);
    g.sh[1] = g.r.AddShadow(s1);
    g.sh[2] = g.r.AddShadow(s2);

    BuildCards();
    Paint(DamageAll());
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

        if (g.anim) {
            bool moving = false;
            Rect damage;
            for (Card& c : g.cards) {
                if (c.level == c.target) continue;
                float step = dt / 0.16f;   // 160ms 过渡
                float old = c.level;
                c.level += (c.target > c.level ? 1.f : -1.f) * std::min(step, std::abs(c.target - c.level));
                c.level = Clampf(c.level, 0.f, 2.f);
                if (c.level != old) {
                    damage = damage.Union(c.rect.Inflate(32.f));
                    moving = true;
                }
            }
            if (moving) Paint(damage);
            g.anim = moving;
        }

        if (!g.anim)
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 16, QS_ALLINPUT);
        else
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 8, QS_ALLINPUT);
    }

    CoUninitialize();
    return 0;
}
