// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 离屏自检：不创建窗口，画一帧典型界面并输出 PNG。

#include "xgui/Renderer.h"
#include "xgui/Typography.h"
#include "xgui/Easing.h"

#include <windows.h>
#include <wincodec.h>

#include <cmath>
#include <cstdio>
#include <string>

using namespace xgui;

namespace {

const Color kBg = Color::Hex(0xFFF5F5F7);
const Color kSurface = Color::Hex(0xFFFFFFFF);
const Color kText = Color::Hex(0xFF1B1B1F);
const Color kTextSecondary = Color::Hex(0xFF616161);
const Color kAccent = Color::Hex(0xFF0F6CBD);
const Color kAccentHover = Color::Hex(0xFF115EA3);
const Color kBorder = Color::Hex(0xFFE0E0E0);
const Color kSubtle = Color::Hex(0xFFF0F0F0);

uint32_t Text(Renderer& r, const std::wstring& s, float size, int weight = 400,
              const std::string& = "") {
    TextSpec spec;
    spec.size = size;
    spec.weight = weight;
    return r.AddText(s, spec);
}

void Card(Renderer& r, DrawList& dl, const Rect& rc, uint32_t shadow, const std::wstring& title,
          const std::wstring& body, bool hovered) {
    dl.Shadow(rc, 6.f, shadow);
    dl.FillRound(rc, 6.f, kSurface);
    // 顶部头像 + 标题
    dl.FillRound(Rect(rc.x + 16.f, rc.y + 16.f, 40.f, 40.f), 6.f, kAccent);
    dl.Text(Text(r, L"X", 16.f, 600), Rect(rc.x + 28.f, rc.y + 26.f, 16.f, 16.f), Color::White());
    dl.Text(Text(r, title, 15.f, 600), Rect(rc.x + 68.f, rc.y + 20.f, 200.f, 20.f), kText);
    dl.Text(Text(r, L"XG Studio · 刚刚", 11.f), Rect(rc.x + 68.f, rc.y + 40.f, 200.f, 14.f),
            kTextSecondary);

    dl.Text(Text(r, body, 13.f), Rect(rc.x + 16.f, rc.y + 72.f, rc.w - 32.f, 60.f), kText);

    // 底部按钮
    Rect btn(rc.x + 16.f, rc.y + rc.h - 48.f, 76.f, 30.f);
    dl.FillRound(btn, 2.f, hovered ? kAccentHover : kAccent);
    dl.Text(Text(r, L"查看", 13.f, 600), Rect(btn.x + 24.f, btn.y + 8.f, 40.f, 18.f),
            Color::White());

    Rect btn2(rc.x + 100.f, rc.y + rc.h - 48.f, 76.f, 30.f);
    dl.StrokeRound(btn2, 2.f, 1.f, kBorder);
    dl.Text(Text(r, L"忽略", 13.f), Rect(btn2.x + 24.f, btn2.y + 8.f, 40.f, 18.f), kText);
}

} // namespace

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Renderer r;
    if (!r.InitOffscreen(1280, 800, 120.f)) {
        wprintf(L"renderer init failed\n");
        return 1;
    }

    ShadowSpec low;
    low.count = 1;
    low.layers[0] = { 5.f, 0.f, 1.f, Color::Black(0.14f) };

    ShadowSpec high;
    high.count = 2;
    high.layers[0] = { 6.f, 0.f, 2.f, Color::Black(0.18f) };
    high.layers[1] = { 20.f, 0.f, 6.f, Color::Black(0.12f) };

    uint32_t shLow = r.AddShadow(low);
    uint32_t shHigh = r.AddShadow(high);

    DrawList dl;
    const Rect client = r.ClientRect();

    dl.FillRect(client, kBg);

    // 顶栏
    dl.FillRect(Rect(0.f, 0.f, client.w, 56.f), kSurface);
    dl.Text(Text(r, L"XGStudio", 18.f, 600), Rect(20.f, 18.f, 200.f, 24.f), kText);
    dl.Text(Text(r, L"组件库 · 渲染器自检", 12.f), Rect(112.f, 22.f, 220.f, 16.f), kTextSecondary);
    dl.Line(Point(0.f, 55.5f), Point(client.w, 55.5f), 1.f, kBorder);

    // 三张卡片
    float x = 24.f, y = 88.f, cw = 300.f, ch = 196.f, gap = 20.f;
    Card(r, dl, Rect(x, y, cw, ch), shHigh, L"渲染器就绪", L"持久场景位图 + 脏区重绘，\n只拷贝变化区域。", true);
    Card(r, dl, Rect(x + cw + gap, y, cw, ch), shLow, L"命令层", L"控件只产出 POD 命令，\n拿不到设备上下文。", false);
    Card(r, dl, Rect(x + (cw + gap) * 2.f, y, cw, ch), shLow, L"阴影缓存", L"按规格烘焙，动画只缩放，\n不重烘。", false);

    // 第二排：标签、开关样式、进度条
    float y2 = y + ch + 40.f;
    dl.Text(Text(r, L"控件样本", 13.f, 600), Rect(24.f, y2, 120.f, 18.f), kTextSecondary);

    float tagY = y2 + 32.f;
    dl.FillRound(Rect(24.f, tagY, 64.f, 26.f), 13.f, kSubtle);
    dl.Text(Text(r, L"设计", 12.f), Rect(38.f, tagY + 5.f, 40.f, 16.f), kText);
    dl.FillRound(Rect(96.f, tagY, 76.f, 26.f), 13.f, Color::Hex(0xFFE8F1FB));
    dl.Text(Text(r, L"Direct2D", 12.f), Rect(106.f, tagY + 5.f, 60.f, 16.f), kAccent);

    // 进度条
    Rect bar(220.f, tagY + 8.f, 220.f, 8.f);
    dl.FillRound(bar, 4.f, kSubtle);
    dl.FillRound(Rect(bar.x, bar.y, 120.f, bar.h), 4.f, kAccent);

    // 圆角裁剪 + 圆形头像
    Rect avatarArea(470.f, tagY - 8.f, 48.f, 48.f);
    dl.PushClipRound(avatarArea, 24.f);
    dl.FillRect(avatarArea, Color::Hex(0xFF24425C));
    dl.Text(Text(r, L"大", 20.f, 600), Rect(avatarArea.x + 12.f, avatarArea.y + 11.f, 30.f, 26.f),
            Color::White());
    dl.PopClip();
    // 头像叠层（无裁剪，圆形绘制）
    dl.Circle(Point(544.f, tagY + 16.f), 24.f, Color::Hex(0xFF0B5A9E));
    dl.Text(Text(r, L"肥", 20.f, 600), Rect(532.f, tagY + 4.f, 30.f, 26.f), Color::White());

    // 列表
    float listY = tagY + 70.f;
    dl.FillRound(Rect(24.f, listY, 620.f, 150.f), 6.f, kSurface);
    for (int i = 0; i < 3; ++i) {
        float rowY = listY + 8.f + i * 44.f;
        dl.Text(Text(r, L"列表项 " + std::to_wstring(i + 1), 13.f), Rect(40.f, rowY + 6.f, 160.f, 18.f), kText);
        dl.Text(Text(r, L"描述文字", 12.f), Rect(210.f, rowY + 7.f, 200.f, 16.f), kTextSecondary);
        if (i < 2) dl.Line(Point(40.f, rowY + 36.5f), Point(628.f, rowY + 36.5f), 1.f, kBorder);
    }

    // 首帧：含阴影烘焙
    r.ResetFrameStats();
    r.Draw(dl, client);
    double firstMs = r.GetStats().lastCpuMs;
    uint32_t bakes = r.GetStats().bakedShadows;

    // 稳态整帧：阴影全部命中缓存
    r.ResetFrameStats();
    r.Draw(dl, client);
    double fullMs = r.GetStats().lastCpuMs;

    // 局部脏区：只重绘一张卡片
    r.ResetFrameStats();
    r.Draw(dl, Rect(24.f, 88.f, 300.f, 196.f));
    double dirtyMs = r.GetStats().lastCpuMs;

    bool ok = r.SavePng(L"rendercheck.png");

    // 字体阶梯实测：行盒高度必须等于规范行的 line-height
    int typeBad = 0;
    wprintf(L"type ramp:\n");
    for (int i = 0; i < (int)TypeRole::Count; ++i) {
        TypeRole role = (TypeRole)i;
        TypeStyle ts = TypeStyleFor(role);
        TextSpec s;
        s.size = ts.size;
        s.weight = ts.weight;
        s.lineHeight = ts.line;
        Rect b = r.TextBounds(r.AddText(L"Hg 中文 Ag 123", s));
        bool good = std::abs(b.h - ts.line) <= 0.6f;
        if (!good) typeBad++;
        wprintf(L"  %-22hs %.0f/%.0f  box=%.1f  %s\n", TypeRoleName(role), ts.size, ts.line, b.h,
                good ? L"ok" : L"BAD");
    }
    if (typeBad) ok = false;

    // 缓动曲线：端点必须是 0/1，且全程单调（不反复横跳）
    int easeBad = 0;
    struct { const char* n; CubicBezier c; } cs[] = {
        { "linear", curves::linear },
        { "easyEase", curves::easyEase },
        { "easyEaseMax", curves::easyEaseMax },
        { "decelerateMin", curves::decelerateMin },
        { "decelerateMid", curves::decelerateMid },
        { "decelerateMax", curves::decelerateMax },
        { "accelerateMin", curves::accelerateMin },
        { "accelerateMid", curves::accelerateMid },
        { "accelerateMax", curves::accelerateMax },
    };
    for (auto& e : cs) {
        bool good = std::abs(e.c.Eval(0.f)) < 1e-4f && std::abs(e.c.Eval(1.f) - 1.f) < 1e-4f;
        float prev = -1.f;
        for (int i = 0; i <= 40; ++i) {
            float y = e.c.Eval(i / 40.f);
            if (y < prev - 1e-4f) good = false;
            prev = y;
        }
        if (!good) easeBad++;
        wprintf(L"  %-14hs y(0.25)=%.3f y(0.50)=%.3f y(0.75)=%.3f %s\n", e.n,
                e.c.Eval(0.25f), e.c.Eval(0.5f), e.c.Eval(0.75f), good ? L"ok" : L"BAD");
    }
    if (easeBad) ok = false;

    // 脏区剔除必须按"变换后"的坐标算：滚动容器会把内容整体往上推，
    // 命令里存的还是内容坐标（上千像素），拿它直接和窗口比就会把整段剔掉。
    // 这里一条平移后在视口内、一条始终在视口外，前者必须留、后者必须剔。
    {
        DrawList t;
        t.PushTranslate(0.f, -600.f);
        t.FillRect(Rect(10.f, 1200.f, 200.f, 100.f), kAccent);   // 平移后 y = 600，可见
        t.PopTransform();
        t.FillRect(Rect(10.f, 3000.f, 200.f, 100.f), kAccent);   // 真在窗口外
        r.ResetFrameStats();
        r.Draw(t, client);
        const bool cullOk = r.GetStats().cmdsSkipped == 1;
        wprintf(L"cull after translate: skipped=%u (want 1) %s\n", r.GetStats().cmdsSkipped,
                cullOk ? L"ok" : L"BAD");
        if (!cullOk) ok = false;
    }

    wprintf(L"png=%d first=%.2fms(warm bakes=%u) full=%.3fms dirty=%.3fms hr=0x%08lX cmds=%u\n",
            ok ? 1 : 0, firstMs, bakes, fullMs, dirtyMs,
            (unsigned long)r.GetStats().lastHr, r.GetStats().drawCalls);
    CoUninitialize();
    return ok ? 0 : 2;
}
