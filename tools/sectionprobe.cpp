// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// SectionPage 离屏自检：不创建窗口，量一页 40 段的 section 列表，
// 在顶部、中段、末尾各画一帧 PNG，并打印实例数（虚拟化的唯一硬指标）。

#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"

#include "xgui/components/Button.h"
#include "xgui/components/SectionPage.h"
#include "xgui/components/StackPanel.h"
#include "xgui/components/VirtualStack.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace xgui;

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Renderer r;
    if (!r.InitOffscreen(1080, 760, 96.f)) {
        wprintf(L"renderer init failed\n");
        return 1;
    }
    r.LoadFontFile(L"icons.ttf");

    Theme theme;
    ApplyFluent2(theme);

    SectionPage page;
    page.AttachTheme(&theme);
    page.SetGap(24.f);

    std::vector<SectionPage::Entry> secs;
    for (int i = 0; i < 40; ++i) {
        SectionPage::Entry e;
        e.title = L"第 " + std::to_wstring(i + 1) + L" 段 · 三个按钮";
        e.note = L"这一段是虚拟列表里的内容，滚出视口就不存在";
        e.estimate = 92.f;
        e.build = [i] {
            auto* row = new StackPanel();
            row->SetOrientation(StackPanel::Orientation::Horizontal);
            row->SetGap(12.f);
            for (int k = 0; k < 3; ++k) {
                auto* b = new Button();
                b->SetText(L"按钮 " + std::to_wstring(i + 1) + L"-" + std::to_wstring(k + 1));
                b->SetVariant(k == 0 ? "primary" : (k == 1 ? "secondary" : "subtle"));
                row->AddChild(b);
            }
            return row;
        };
        secs.push_back(std::move(e));
    }
    page.Arrange(Rect(0.f, 0.f, 780.f, 720.f));
    page.SetSections(std::move(secs));

    auto frame = [&](const wchar_t* path) {
        DrawList dl;
        dl.FillRect(Rect(0.f, 0.f, 1080.f, 760.f), Color::Hex(0xFFF3F3F3));
        page.Paint(r, dl, page.Style());
        r.Draw(dl, r.ClientRect());
        return r.SavePng(path);
    };

    bool ok = frame(L"section-top.png");
    wprintf(L"top   live=%d first=%d last=%d contentH=%.0f\n", page.LiveCount(), page.FirstVisible(),
            page.LastVisible(), page.Stack()->ContentHeight());

    page.ScrollTo(620.f);
    frame(L"section-mid.png");
    wprintf(L"mid   live=%d first=%d last=%d\n", page.LiveCount(), page.FirstVisible(), page.LastVisible());

    // 浮层锚点：滚了之后，控件的内容坐标不变，屏幕坐标必须跟着上移同样多。
    // 现场找第一个还在树上的按钮，别缓存指针（块会被回收重绑）。
    Control* liveBtn = nullptr;
    {
        std::vector<Control*> stack{ &page };
        while (!stack.empty() && !liveBtn) {
            Control* c = stack.back();
            stack.pop_back();
            if (dynamic_cast<Button*>(c)) { liveBtn = c; break; }
            for (Control* k : c->Children()) stack.push_back(k);
        }
    }
    if (liveBtn) {
        const float sy = liveBtn->ScreenBounds().y;
        const float by = liveBtn->Bounds().y;
        wprintf(L"anchor delta=%.0f (expect %.0f) %s\n", by - sy, page.Offset(),
                std::fabs((by - sy) - page.Offset()) < 0.5f ? L"ok" : L"BAD");
    }

    page.ScrollTo(page.MaxOffset());
    frame(L"section-end.png");
    wprintf(L"end   live=%d first=%d last=%d max=%.0f\n", page.LiveCount(), page.FirstVisible(),
            page.LastVisible(), page.MaxOffset());

    CoUninitialize();
    return ok ? 0 : 2;
}
