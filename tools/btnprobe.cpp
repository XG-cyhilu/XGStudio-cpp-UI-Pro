// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 大按钮离屏探针：不创建窗口，把 Button 摆成几种不合常规的尺寸（高的、宽的、
// 被挤窄的、字号被调到撑破的），逐张离屏画出来读像素：
//
//   1. 内容不许画出按钮矩形——框外必须还是背景色（以前字直接压在按钮外面）；
//   2. 字号要跟着按钮走——高按钮里的字得比标准档大，否则 96 高里飘一个 14pt。
// 最后再拼一张总图，肉眼看比例。

#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"
#include "xgui/components/Button.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace xgui;

namespace {

int g_pass = 0;
int g_fail = 0;

void Check(const char* what, bool ok, const std::wstring& detail = L"") {
    if (ok) { ++g_pass; return; }
    ++g_fail;
    wprintf(L"FAIL %hs %s\n", what, detail.c_str());
}

const Color kBg = Color::Hex(0xFFF3F3F3);
bool g_debugOnce = true;

// 画一个按钮，返回框外"不是背景色"的像素数，以及框内文字的包围盒高度
struct Shot {
    int outsidePx = 0;
    float textH = 0.f;     // 框内与底色不同的像素上下跨度
    float textW = 0.f;
};

Shot RenderButton(Renderer& r, const Theme& theme, const wchar_t* text, const char* variant,
                  float w, float h) {
    const Rect rc(40.f, 40.f, w, h);
    DrawList dl;
    dl.FillRect(Rect(0.f, 0.f, 300.f, 200.f), kBg);
    Button b;
    b.AttachTheme(const_cast<Theme*>(&theme));
    b.SetText(text);
    b.SetVariant(variant);
    b.Arrange(rc);
    b.Paint(r, dl, b.Style());
    r.Draw(dl, Rect(0.f, 0.f, 300.f, 200.f));

    std::vector<uint8_t> px;
    int pw = 0, ph = 0;
    Shot out;
    if (!r.ReadPixels(&px, &pw, &ph) || pw <= 0) return out;

    // 框外：任何和背景色差超过 3 级的像素都算漏出去了（Color 分量是 0..1 浮点，
    // 读回来是 BGRA，所以 p[0]=B、p[1]=G、p[2]=R）
    const int rB = (int)std::lround(kBg.b * 255.f);
    const int rG = (int)std::lround(kBg.g * 255.f);
    const int rR = (int)std::lround(kBg.r * 255.f);
    for (int y = 0; y < ph; ++y) {
        const uint8_t* row = px.data() + (size_t)y * pw * 4;
        for (int x = 0; x < pw; ++x) {
            const uint8_t* p = row + (size_t)x * 4;
            // 描边和圆角本身会抗锯齿溢出 1px，判定留 1px 余量
            bool inside = (x >= (int)rc.x - 1 && x <= (int)(rc.x + rc.w) &&
                           y >= (int)rc.y - 1 && y <= (int)(rc.y + rc.h));
            if (inside) continue;
            if (std::abs(p[0] - rB) > 3 || std::abs(p[1] - rG) > 3 || std::abs(p[2] - rR) > 3)
                ++out.outsidePx;
        }
    }

    // 框内：找"既不是底色蓝也不算纯背景"的像素跨度（字是白的/深的）
    float minY = 1e6f, maxY = -1e6f, minX = 1e6f, maxX = -1e6f;
    for (int y = (int)rc.y; y < (int)(rc.y + rc.h); ++y) {
        const uint8_t* row = px.data() + (size_t)y * pw * 4;
        for (int x = (int)rc.x; x < (int)(rc.x + rc.w); ++x) {
            const uint8_t* p = row + (size_t)x * 4;
            // 只认很亮（白字）或很暗（深字），中间调是按钮底色
            const int lum = (p[2] + p[1] + p[0]) / 3;
            const bool bright = lum > 235;
            const bool dark = lum < 80;
            if (!bright && !dark) continue;
            minY = (std::min)(minY, (float)y);
            maxY = (std::max)(maxY, (float)y);
            minX = (std::min)(minX, (float)x);
            maxX = (std::max)(maxX, (float)x);
        }
    }
    if (maxY > minY) {
        out.textH = maxY - minY + 1.f;
        out.textW = maxX - minX + 1.f;
    }
    return out;
}

} // namespace

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Renderer r;
    if (!r.InitOffscreen(300, 200, 96.f)) {
        printf("renderer init failed\n");
        return 1;
    }
    Theme theme;
    ApplyFluent2(theme);
    Theme big;
    ApplyFluent2(big);
    big.SetNumber("button.font.size", 24.0, Origin::Code);

    struct Case {
        const char* name;
        const wchar_t* text;
        const char* variant;
        float w, h;
        bool useBigTheme;
    };
    const Case cases[] = {
        { "标准 112x32", L"主按钮", "primary", 112.f, 32.f, false },
        { "加高 180x64", L"主按钮", "primary", 180.f, 64.f, false },
        { "大块 280x96", L"开始使用", "primary", 280.f, 96.f, false },
        { "挤窄 150x32", L"一个特别特别长的按钮名字在这里", "secondary", 150.f, 32.f, false },
        { "极窄 88x28", L"取消", "secondary", 88.f, 28.f, false },
        { "字号 24 撑 32 高", L"大字号按钮", "primary", 200.f, 32.f, true },
    };

    for (const Case& c : cases) {
        Shot s = RenderButton(r, c.useBigTheme ? big : theme, c.text, c.variant, c.w, c.h);
        wprintf(L"%-18hs 框外漏出=%d px  字宽=%.0f 字高=%.0f\n", c.name, s.outsidePx, s.textW,
                s.textH);
        std::wstring d = L"outside=" + std::to_wstring(s.outsidePx);
        Check((std::string(c.name) + " 不出框").c_str(), s.outsidePx == 0, d);
        Check((std::string(c.name) + " 有字").c_str(), s.textH > 0.f);
    }

    // 字号适配：64 高的按钮里，字要比 32 高那档明显大
    {
        const float h32 = RenderButton(r, theme, L"主按钮", "primary", 112.f, 32.f).textH;
        const float h64 = RenderButton(r, theme, L"主按钮", "primary", 180.f, 64.f).textH;
        const float h96 = RenderButton(r, theme, L"开始使用", "primary", 280.f, 96.f).textH;
        Check("64 高字号放大", h64 > h32 + 3.f, L"32=" + std::to_wstring((int)h32) +
              L" 64=" + std::to_wstring((int)h64));
        Check("96 高字号放大", h96 > h32 + 3.f, L"96=" + std::to_wstring((int)h96));
    }

    // 再出一张总图：断言只能证明"没出框"，比例好不好看还得眼睛判
    {
        Renderer sheet;
        if (sheet.InitOffscreen(760, 520, 96.f)) {
            Theme t;
            ApplyFluent2(t);
            Theme tb;
            ApplyFluent2(tb);
            tb.SetNumber("button.font.size", 24.0, Origin::Code);

            DrawList dl;
            dl.FillRect(Rect(0.f, 0.f, 760.f, 520.f), kBg);
            float y = 32.f;
            for (const Case& c : cases) {
                Button b;
                b.AttachTheme(c.useBigTheme ? &tb : &t);
                b.SetText(c.text);
                b.SetVariant(c.variant);
                b.Arrange(Rect(32.f, y, c.w, c.h));
                b.Paint(sheet, dl, b.Style());
                y += c.h + 28.f;
            }
            sheet.Draw(dl, sheet.ClientRect());
            sheet.SavePng(L"btnprobe.png");
        }
    }

    printf("btnprobe: %d pass, %d fail\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
