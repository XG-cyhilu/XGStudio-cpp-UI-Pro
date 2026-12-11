// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 演示程序：卡片网格 + 悬停抬升（高度动画）+ 脏区重绘。

#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/Easing.h"
#include "xgui/Elevation.h"
#include "xgui/packs/Fluent2.h"

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>

#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>

#pragma comment(lib, "shell32.lib")

using namespace xgui;

namespace {

const Color kBg = Color::Hex(0xFFF5F5F7);
const Color kSurface = Color::Hex(0xFFFFFFFF);
const Color kText = Color::Hex(0xFF1B1B1F);
const Color kTextSecondary = Color::Hex(0xFF616161);
const Color kAccent = Color::Hex(0xFF0F6CBD);
const Color kBorder = Color::Hex(0xFFE4E4E4);

struct Card {
    Rect rect;           // 布局矩形（不随高度变化）
    float level = 0.f;   // 当前高度，范围由使用者定义
    float target = 0.f;
    float from = 0.f;    // 本次过渡的起点（曲线要固定起点，不能累加）
    float elapsed = 0.f;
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
    bool tracking = false;
    bool fullPaint = false;   // F11：每帧整屏重绘（排除脏区因素）
    bool noShadow = false;    // F9：关闭阴影（排除毛玻璃/阴影因素）
    bool dbgLog = false;      // F8：写逐帧日志
    bool verify = false;      // F10：渲染器内部校验即将上屏的缓冲
    int autoMs = 0;           // --autohover N：内部自己驱动悬停，不碰真实鼠标
    int autoNext = 0;
    int frames = 0;
    Rect lastDamage;
};

App g;

// 从主题解析出来的绘制参数。常量只是"调用点默认值"，主题里有值就覆盖。
struct Tok {
    Color bg = kBg;
    Color surface = kSurface;
    Color text = kText;
    Color textSecondary = kTextSecondary;
    Color accent = kAccent;
    Color border = kBorder;
    float radiusCard = 6.f;
    float radiusButton = 2.f;
};

Tok g_tok;
Theme g_theme;   // 预设 < xml < 代码

// 调试：把每帧的运动与重绘写进 anim.log（只用于排查抖动，不影响渲染）
FILE* g_dbg = nullptr;
void Dbg(const char* fmt, ...) {
    if (!g_dbg || !g.dbgLog) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_dbg, fmt, ap);
    va_end(ap);
    fputc('\n', g_dbg);
    fflush(g_dbg);
}

void ApplyThemeTokens(bool rebuildShadows) {
    Theme& th = g_theme;
    g_tok.bg = th.ColorOf("surface.base", kBg);
    g_tok.surface = th.ColorOf("surface.card", kSurface);
    g_tok.text = th.ColorOf("text.primary", kText);
    g_tok.textSecondary = th.ColorOf("text.secondary", kTextSecondary);
    g_tok.accent = th.ColorOf("accent.base", kAccent);
    g_tok.border = th.ColorOf("stroke.subtle", kBorder);
    g_tok.radiusCard = th.Number("card.radius", 6.f);
    g_tok.radiusButton = th.Number("button.radius", 2.f);

    if (!rebuildShadows) return;
    auto mk = [&](const char* tier, float defN) {
        float n = th.Number(std::string("shadow.") + tier + ".n", defN);
        return Elevation(n, false);
    };
    g.sh[0] = g.r.AddShadow(mk("card", 2.f));
    g.sh[1] = g.r.AddShadow(mk("hover", 16.f));
    g.sh[2] = g.r.AddShadow(mk("overlay", 28.f));
}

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
        Card c;
        c.rect = Rect(margin + col * (cw + gap), 72.f + row * (ch + gap), cw, ch);
        c.title = g.r.AddText(L"卡片 " + std::to_wstring(i + 1), ts, cw - 32.f);
        c.body = g.r.AddText(L"高度由使用者定义，悬停 +1、按下 -1。", bs, cw - 32.f);
        g.cards.push_back(c);
    }
}

void PaintCard(const Card& c, float level) {
    float lift = level * 6.f;
    Rect rc = c.rect;
    rc.y -= lift;
    if (!g.noShadow) {
        uint32_t sid = g.sh[level <= 0.5f ? 0 : (level <= 1.5f ? 1 : 2)];
        g.dl.Shadow(rc, g_tok.radiusCard, sid);   // 阴影必须先于本体绘制
    }
    g.dl.FillRound(rc, g_tok.radiusCard, g_tok.surface);
    g.dl.Text(c.title, Rect(rc.x + 16.f, rc.y + 16.f, rc.w - 32.f, 22.f), g_tok.text);
    g.dl.Text(c.body, Rect(rc.x + 16.f, rc.y + 44.f, rc.w - 32.f, 60.f), g_tok.textSecondary);
    g.dl.Line(Point(rc.x + 16.f, rc.y + 120.5f), Point(rc.R() - 16.f, rc.y + 120.5f), 1.f,
              g_tok.border);
    g.dl.FillRound(Rect(rc.x + 16.f, rc.y + 134.f, 72.f, 26.f), g_tok.radiusButton, g_tok.accent);
}

void Paint(const Rect& inDirty) {
    Rect dirty = g.fullPaint ? g.r.ClientRect() : inDirty;
    g.lastDamage = dirty;
    g.dl.Reset();
    g.dl.FillRect(g.r.ClientRect(), g_tok.bg);
    for (const Card& c : g.cards) {
        if (!c.rect.Intersects(dirty)) continue;
        PaintCard(c, c.level);
    }
    Dbg("paint damage=%.1f,%.1f %.1fx%.1f cards=%zu", dirty.x, dirty.y, dirty.w, dirty.h, g.cards.size());
    g.r.Draw(g.dl, dirty);
    g.r.Present();
}

// 阴影外扩 + 抬升位移，脏区必须算进去，否则回落时会残留幽灵阴影
float DamagePad() { return g.r.ShadowPad(g.sh[2]) + 8.f; }
Rect DamageOf(const Card& c) { return c.rect.Inflate(DamagePad()); }

void OnHover(int idx) {
    if (idx == g.hot) return;
    Rect damage;
    if (g.hot >= 0) damage = DamageOf(g.cards[g.hot]);
    Dbg("hover idx=%d prev=%d", idx, g.hot);
    g.hot = idx;
    for (Card& c : g.cards) {
        float next = (&c - g.cards.data() == (ptrdiff_t)idx) ? 1.f : 0.f;
        if (next == c.target) continue;
        c.from = c.level;      // 改向时从当前值接着走，不跳
        c.elapsed = 0.f;
        c.target = next;
    }
    if (idx >= 0) damage = damage.Union(DamageOf(g.cards[idx]));
    g.anim = true;
    Paint(damage);
}

void StepAnimation(float dt) {
    bool moving = false;
    Rect damage;
    const CubicBezier ease = curves::decelerateMid;   // 起来快、落定稳
    const float kMotion = 0.16f;                     // 160ms
    for (Card& c : g.cards) {
        float diff = c.target - c.level;
        if (std::abs(diff) < 1e-3f) {
            c.level = c.target;
            continue;
        }
        c.elapsed += dt;
        float t = (std::min)(1.f, c.elapsed / kMotion);
        if (t >= 1.f) c.level = c.target;
        else c.level = c.from + (c.target - c.from) * ease.Eval(t);
        damage = damage.Union(DamageOf(c));
        moving = true;
    }
    if (moving) Paint(damage);
    g.anim = moving;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && g.r.Ready()) {
            RECT rc; GetClientRect(hwnd, &rc);
            g.r.Resize((int)(rc.right - rc.left), (int)(rc.bottom - rc.top), g.dpi);
            g.r.InvalidateAll();
            BuildCards();
            Paint(g.r.ClientRect());
        }
        return 0;
    case WM_DPICHANGED: {
        g.dpi = (float)HIWORD(wp);
        RECT* sug = (RECT*)lp;
        SetWindowPos(hwnd, nullptr, sug->left, sug->top, sug->right - sug->left,
                     sug->bottom - sug->top, SWP_NOZORDER | SWP_NOACTIVATE);
        if (g.r.Ready()) {
            RECT rc; GetClientRect(hwnd, &rc);
            g.r.Resize((int)(rc.right - rc.left), (int)(rc.bottom - rc.top), g.dpi);
            g.r.InvalidateAll();
            BuildCards();
            Paint(g.r.ClientRect());
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        float scale = g.r.Scale();
        Point dp(p.x / scale, p.y / scale);
        Dbg("mm raw=%d,%d dip=%.1f,%.1f scale=%.2f", (int)p.x, (int)p.y, dp.x, dp.y, scale);
        int hit = -1;
        for (size_t i = 0; i < g.cards.size(); ++i)
            if (g.cards[i].rect.Contains(dp)) { hit = (int)i; break; }
        OnHover(hit);
        if (!g.tracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            g.tracking = true;
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g.tracking = false;
        OnHover(-1);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) PostQuitMessage(0);
        if (wp == VK_F12) g.r.SavePng(L"frame.png");   // 调试：导出场景位图
        if (wp == VK_F10) {                            // 调试：上屏自检（结果写 xgui.log）
            g.verify = !g.verify;
            g.r.SetVerifyPresent(g.verify);
        }
        if (wp == VK_F8) {                             // 调试：逐帧日志
            g.dbgLog = !g.dbgLog;
            Dbg("dbgLog=%d", g.dbgLog ? 1 : 0);
        }
        if (wp == VK_F9) {                             // 调试：开关阴影
            g.noShadow = !g.noShadow;
            g.r.InvalidateAll();
            Paint(g.r.ClientRect());
        }
        if (wp == VK_F11) {                            // 调试：整屏重绘
            g.fullPaint = !g.fullPaint;
            g.r.InvalidateAll();
            Paint(g.r.ClientRect());
        }
        if (wp == VK_F5) {                              // 热重载 theme.xml
            std::string err;
            if (g_theme.ReloadXml(&err)) {
                ApplyThemeTokens(true);
                g.r.InvalidateAll();
                Paint(g.r.ClientRect());
            }
        }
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

    {   // --autohover N：内部自己驱动悬停，不碰真实鼠标，用来复现"脏区抖动"
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        for (int i = 1; argv && i + 1 < argc; ++i) {
            if (!wcscmp(argv[i], L"--autohover")) {
                g.autoMs = _wtoi(argv[i + 1]);
                g.verify = true;
                g.r.SetVerifyPresent(true);
                g.dbgLog = true;
            }
        }
        if (argv) LocalFree(argv);
    }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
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
        MessageBoxW(hwnd, L"渲染器初始化失败（详细原因见 xgui.log）", L"XGStudio", MB_ICONERROR);
        return 2;
    }
    g.dpi = g.r.Dpi();
    { char logPath[64]; sprintf_s(logPath, "anim-%lu.log", GetCurrentProcessId()); g_dbg = fopen(logPath, "w"); }

    // 预设 → xml → 代码，三级级联。没有 theme.xml 就只用预设。
    ApplyFluent2(g_theme);
    std::string xmlErr;
    if (!g_theme.LoadXmlFile(L"theme.xml", &xmlErr) && !xmlErr.empty())
        OutputDebugStringW(L"theme.xml 未加载\n");
    ApplyThemeTokens(true);

    BuildCards();
    Paint(g.r.ClientRect());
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

        if (g.autoMs > 0) {                 // 内部驱动悬停：每 N ms 在卡 1 与卡 6 之间切换
            g.autoNext -= (int)(dt * 1000.f + 0.5f);
            if (g.autoNext <= 0) {
                g.autoNext = g.autoMs;
                static bool flip = false;
                flip = !flip;
                OnHover(flip ? 0 : 5);
            }
            if (++g.frames > 400) PostQuitMessage(0);   // 自检跑够帧数自动收工
        }
        if (g.anim) StepAnimation(dt);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, g.anim ? 8 : 32, QS_ALLINPUT);
    }

    if (g_dbg) fclose(g_dbg);
    // 不调 CoUninitialize：渲染器是全局的，析构在 main 返回之后，
    // COM 先反初始化会让 D3D/DWrite/WIC 的释放踩空。
    return 0;
}
