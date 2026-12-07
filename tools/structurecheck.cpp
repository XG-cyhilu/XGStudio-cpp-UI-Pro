// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 结构类控件自检：Expander / BreadcrumbBar / SelectorBar。
//
// 这三件事都是"尺寸会变"的控件，数值断言比看图靠谱：
//   - Expander 折叠时只占 header 高，展开时多出内容高 + 底部内边距；
//     动画过程中要靠冒泡让父容器把后面的兄弟顶下去。
//   - BreadcrumbBar 超宽要折叠，且任何情况下都不许把项甩到可用宽外面。
//   - SelectorBar 的胶囊停在选中项上（左右各让 2），等宽模式下每项一样宽。
//
// 内容的固定尺寸用 Fixed（假控件），断言才不跟字体走。

#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"

#include "xgui/Panel.h"
#include "xgui/components/StackPanel.h"
#include "xgui/components/Expander.h"
#include "xgui/components/BreadcrumbBar.h"
#include "xgui/components/SelectorBar.h"
#include "xgui/components/TitleBar.h"
#include "xgui/components/Paging.h"
#include "xgui/components/MenuBar.h"
#include "xgui/components/Menu.h"
#include "xgui/components/TabView.h"
#include "xgui/components/CommandBarFlyout.h"
#include "xgui/components/Button.h"
#include "xgui/components/Text.h"

#include <cmath>
#include <cstdio>

using namespace xgui;

namespace {

int g_pass = 0;
int g_fail = 0;

void Check(const char* what, float got, float want, float eps = 0.5f) {
    if (std::fabs(got - want) <= eps) {
        ++g_pass;
        return;
    }
    ++g_fail;
    printf("FAIL %-44s got=%.2f want=%.2f\n", what, got, want);
}

void CheckTrue(const char* what, bool ok) {
    if (ok) {
        ++g_pass;
        return;
    }
    ++g_fail;
    printf("FAIL %-44s (false)\n", what);
}

// 固定尺寸的假控件，不碰字体
class Fixed : public Control {
public:
    Fixed(float w, float h) : Control("fixed"), w_(w), h_(h) { A11y().role = "box"; }
    Size Measure(const Size& available, Renderer* renderer) override {
        (void)available;
        (void)renderer;
        return Size{ w_, h_ };
    }
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override {
        (void)renderer;
        (void)style;
        dl.FillRound(rect_, 4.f, Color::Hex(0xFFDCE9F7));
        dl.StrokeRound(rect_, 4.f, 1.f, Color::Hex(0xFF9CC4E4));
    }

private:
    float w_ = 0.f;
    float h_ = 0.f;
};

} // namespace

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Renderer r;
    if (!r.InitOffscreen(880, 560, 96.f)) {
        printf("renderer init failed\n");
        return 1;
    }
    Theme theme;
    ApplyFluent2(theme);

    // ---- 1. Expander：折叠 / 展开的期望高度 ----
    {
        Expander ex;
        ex.AttachTheme(&theme);
        ex.SetHeader(L"外观与密度");
        ex.SetContent(new Fixed(120.f, 120.f));

        Size s = ex.Measure(Size{ 400.f, 1e6f }, &r);
        Check("expander collapsed h", s.h, 44.f);
        Check("expander width fills", s.w, 400.f);

        ex.SetIsExpanded(true);
        s = ex.Measure(Size{ 400.f, 1e6f }, &r);
        // 44 header + 120 内容 + 16 底部内边距
        Check("expander expanded h", s.h, 180.f);

        ex.SetIsExpanded(false);
        s = ex.Measure(Size{ 400.f, 1e6f }, &r);
        Check("expander back to collapsed", s.h, 44.f);
    }

    // ---- 2. Expander：展开动画把后面的兄弟顶下去 ----
    {
        StackPanel sp;
        sp.AttachTheme(&theme);
        sp.SetGap(10.f);

        auto* e1 = new Expander();
        e1->SetHeader(L"一");
        e1->SetContent(new Fixed(120.f, 120.f));
        auto* e2 = new Expander();
        e2->SetHeader(L"二");
        sp.AddChild(e1);
        sp.AddChild(e2);

        sp.Measure(Size{ 400.f, 1e6f }, &r);
        sp.Arrange(Rect(0.f, 0.f, 400.f, 98.f));
        Check("expander/parent gap", e2->Bounds().y, 54.f);
        Check("expander/parent total h", sp.Bounds().h, 98.f);

        e1->Tick(0.016f);        // 先跑一帧，之后的展开才走动画
        e1->Toggle();
        for (int i = 0; i < 80; ++i) e1->Tick(0.016f);

        Check("expander/open h", e1->Bounds().h, 180.f);
        Check("expander/pushed sibling y", e2->Bounds().y, 190.f);
        Check("expander/parent grew", sp.Bounds().h, 234.f);
    }

    // ---- 3. BreadcrumbBar：放得下就全展开 ----
    BreadcrumbBar bc;
    bc.AttachTheme(&theme);
    bc.SetItems({ L"此电脑", L"文档", L"XGStudio", L"demo", L"gallery.cpp" });
    Size bcs = bc.Measure(Size{ 1000.f, 1e6f }, &r);
    CheckTrue("bc/measure within avail", bcs.w <= 1000.5f);
    CheckTrue("bc/measure has width", bcs.w > 100.f);
    Check("bc/h", bcs.h, 32.f);
    bc.Arrange(Rect(0.f, 0.f, bcs.w, 32.f));
    CheckTrue("bc/not folded when it fits", !bc.Folded());
    Check("bc/visible count", (float)bc.VisibleCount(), 5.f);
    Check("bc/last item is last", (float)bc.VisibleIndexAt(4), 4.f);
    Check("bc/last right edge", bc.VisibleRectAt(4).R(), bc.TotalWidth());

    // ---- 4. BreadcrumbBar：超宽折叠，且不越界 ----
    {
        const float kAvail = 260.f;
        bc.Arrange(Rect(0.f, 0.f, kAvail, 32.f));
        CheckTrue("bc/folded when narrow", bc.Folded());
        CheckTrue("bc/keeps first item", bc.VisibleIndexAt(0) == 0);
        CheckTrue("bc/keeps last item",
                  bc.VisibleIndexAt(bc.VisibleCount() - 1) == (size_t)4);
        bool inside = true;
        bool overlap = false;
        for (size_t k = 0; k < bc.VisibleCount(); ++k) {
            const Rect rc = bc.VisibleRectAt(k);
            if (rc.x + rc.w > kAvail + 0.5f || rc.w < 0.f) inside = false;
            if (k > 0 && rc.x < bc.VisibleRectAt(k - 1).R() - 0.5f) overlap = true;
        }
        CheckTrue("bc/items inside avail", inside);
        CheckTrue("bc/items not overlapping", !overlap);
        CheckTrue("bc/hides middle items", bc.VisibleCount() < 5);
    }

    // ---- 5. BreadcrumbBar：窄到连首项都放不下，只剩 "… › 末项" ----
    {
        bc.Arrange(Rect(0.f, 0.f, 120.f, 32.f));
        CheckTrue("bc/tiny keeps last item",
                  bc.VisibleIndexAt(bc.VisibleCount() - 1) == (size_t)4);
        bool inside = true;
        for (size_t k = 0; k < bc.VisibleCount(); ++k) {
            const Rect rc = bc.VisibleRectAt(k);
            if (rc.x + rc.w > 120.5f) inside = false;
        }
        CheckTrue("bc/tiny inside avail", inside);
    }

    // ---- 6. SelectorBar：胶囊落在选中项上 ----
    {
        SelectorBar sb;
        sb.AttachTheme(&theme);
        for (const wchar_t* t : { L"概览", L"活动记录", L"设置" }) sb.AddItem(t);
        Size s = sb.Measure(Size{ 600.f, 1e6f }, &r);
        Check("sb/h", s.h, 36.f);
        sb.Arrange(Rect(0.f, 0.f, s.w, 36.f));

        const Rect i0 = sb.ItemRect(0);
        const Rect i1 = sb.ItemRect(1);
        Check("sb/first item at left", i0.x, 0.f);
        Check("sb/items packed by gap", i1.x, i0.R() + 2.f);
        CheckTrue("sb/wider label is wider", i1.w > i0.w);

        // 胶囊初始就在第 0 项上（每侧让 2）
        Rect pill = sb.PillRect();
        Check("sb/pill x", pill.x, i0.x + 2.f);
        Check("sb/pill w", pill.w, i0.w - 4.f);

        // 切到第 2 项：先追，追到位之后应该严丝合缝
        sb.SetSelected(2);
        for (int i = 0; i < 60; ++i) sb.Tick(0.016f);
        const Rect i2 = sb.ItemRect(2);
        pill = sb.PillRect();
        Check("sb/pill moved x", pill.x, i2.x + 2.f, 1.f);
        Check("sb/pill resized w", pill.w, i2.w - 4.f, 1.f);
        Check("sb/selected", (float)sb.Selected(), 2.f);
    }

    // ---- 7. SelectorBar：等宽模式 ----
    {
        SelectorBar sb;
        sb.AttachTheme(&theme);
        sb.SetEqualWidth(true);
        for (const wchar_t* t : { L"日", L"周", L"月" }) sb.AddItem(t);
        Size s = sb.Measure(Size{ 600.f, 1e6f }, &r);
        sb.Arrange(Rect(0.f, 0.f, s.w, 36.f));
        Check("sb/equal w0", sb.ItemRect(0).w, sb.ItemRect(1).w);
        Check("sb/equal w2", sb.ItemRect(2).w, sb.ItemRect(1).w);
        Check("sb/equal packed", sb.ItemRect(1).x, sb.ItemRect(0).R() + 2.f);
    }

    // ---- 9. TitleBar：三个系统键从右往左排，中间是拖拽区 ----
    {
        TitleBar tb;
        tb.AttachTheme(&theme);
        tb.SetTitle(L"文档");
        tb.SetSubtitle(L"未保存");
        tb.Measure(Size{ 800.f, 800.f }, &r);
        tb.Arrange(Rect(0.f, 0.f, 800.f, 32.f));

        Check("tb/height", tb.Bounds().h, 32.f);
        Check("tb/close x", tb.ButtonRect(TitleBar::Button::Close).x, 800.f - 46.f);
        Check("tb/max x", tb.ButtonRect(TitleBar::Button::Maximize).x, 800.f - 92.f);
        Check("tb/min x", tb.ButtonRect(TitleBar::Button::Minimize).x, 800.f - 138.f);
        Check("tb/button w", tb.ButtonRect(TitleBar::Button::Close).w, 46.f);
        // 中间任意一处都是拖拽区，三个键上都不能拖
        CheckTrue("tb/drag in middle", tb.IsDragArea(Point(300.f, 16.f)));
        CheckTrue("tb/close not drag", !tb.IsDragArea(Point(780.f, 16.f)));
        CheckTrue("tb/min not drag", !tb.IsDragArea(Point(670.f, 16.f)));
        // 返回键只在要求显示时出现，且不能让出系统键的位置
        tb.SetShowBack(true);
        tb.Arrange(Rect(0.f, 0.f, 800.f, 32.f));
        Check("tb/back x", tb.ButtonRect(TitleBar::Button::Back).x, 8.f);
    }

    // ---- 10. PagerControl：折叠规则（7 页以内全列，多了首末常驻） ----
    {
        PagerControl pg;
        pg.AttachTheme(&theme);
        pg.Measure(Size{ 600.f, 32.f }, &r);
        pg.Arrange(Rect(0.f, 0.f, 600.f, 32.f));
        CheckTrue("pg/empty slots", pg.SlotCount() == 0);

        pg.SetPageCount(5);
        pg.SetPage(2);
        pg.Arrange(Rect(0.f, 0.f, 600.f, 32.f));
        // 两侧箭头 + 5 页
        Check("pg/5 slots", (float)pg.SlotCount(), 7.f);
        CheckTrue("pg/5 text", pg.SlotText(3) == L"3");

        pg.SetPageCount(10);
        pg.SetPage(5);
        pg.Arrange(Rect(0.f, 0.f, 600.f, 32.f));
        // 箭头 + 1 … 5 6 7 … 10 + 箭头
        Check("pg/10 slots", (float)pg.SlotCount(), 9.f);
        CheckTrue("pg/first", pg.SlotText(1) == L"1");
        CheckTrue("pg/ellipsis lo", pg.SlotText(2) == L"\u2026");
        CheckTrue("pg/cur lo", pg.SlotText(3) == L"5");
        CheckTrue("pg/cur", pg.SlotText(4) == L"6");
        CheckTrue("pg/cur hi", pg.SlotText(5) == L"7");
        CheckTrue("pg/ellipsis hi", pg.SlotText(6) == L"\u2026");
        CheckTrue("pg/last", pg.SlotText(7) == L"10");
        CheckTrue("pg/next arrow no text", pg.SlotText(8).empty());

        // 首尾贴边时省略号只剩一个，断开只剩一页时直接列出来
        pg.SetPage(0);
        pg.Arrange(Rect(0.f, 0.f, 600.f, 32.f));
        Check("pg/page0 slots", (float)pg.SlotCount(), 6.f);
        CheckTrue("pg/page0 second", pg.SlotText(2) == L"2");

        // 页数变少时当前页要被夹回去
        pg.SetPage(9);
        pg.SetPageCount(3);
        Check("pg/clamp page", (float)pg.Page(), 2.f);
    }

    // ---- 11. PipsPager：点宽 + 箭头，页数超一屏才开窗 ----
    {
        PipsPager pips;
        pips.AttachTheme(&theme);
        Size m = pips.Measure(Size{ 800.f, 40.f }, &r);
        // 没页可翻时只剩两侧箭头（各 24 + 8 间隙）
        Check("pips/empty w", m.w, 2.f * 32.f);

        pips.SetPageCount(4);
        Size m2 = pips.Measure(Size{ 800.f, 40.f }, &r);
        // 4 点 8 宽 + 3 个 8 间隙 + 两侧箭头 (24 + 8)
        Check("pips/4 w", m2.w, 4.f * 8.f + 3.f * 8.f + 2.f * 32.f);
        pips.Arrange(Rect(0.f, 0.f, m2.w, 24.f));
        Check("pips/4 h", pips.Bounds().h, 24.f);

        pips.SetPageCount(20);
        Size m3 = pips.Measure(Size{ 800.f, 40.f }, &r);
        // 一屏只开 7 个点
        Check("pips/20 w", m3.w, 7.f * 8.f + 6.f * 8.f + 2.f * 32.f);

        pips.SetArrowButtons(false);
        Size m4 = pips.Measure(Size{ 800.f, 40.f }, &r);
        Check("pips/no arrows w", m4.w, 7.f * 8.f + 6.f * 8.f);

        // 圆点本身很小，命中区要放宽到能点到
        pips.SetPageCount(3);
        pips.SetArrowButtons(false);
        pips.Arrange(Rect(0.f, 0.f, 200.f, 24.f));
        CheckTrue("pips/accepts pointer", pips.AcceptsPointer());
        pips.SetStateBit(ControlState::Disabled, true);
        CheckTrue("pips/disabled rejects", !pips.AcceptsPointer());
    }

    // ---- 12. MenuBar：项横向排开，谁也别压谁 ----
    {
        MenuBar mb;
        mb.AttachTheme(&theme);
        mb.AddItem(L"文件", [](Menu& m) { m.AddItem(L"新建"); });
        mb.AddItem(L"编辑", [](Menu& m) { m.AddItem(L"撤销"); });
        mb.AddItem(L"视图", [](Menu& m) { m.AddItem(L"放大"); });

        Size s = mb.Measure(Size{ 600.f, 40.f }, &r);
        mb.Arrange(Rect(0.f, 0.f, s.w, s.h));
        CheckTrue("mb/items", mb.ItemCount() == 3);
        CheckTrue("mb/order", mb.ItemRect(1).x >= mb.ItemRect(0).R());
        CheckTrue("mb/same row", mb.ItemRect(2).y == mb.ItemRect(0).y);
        CheckTrue("mb/height", mb.ItemRect(0).h <= 32.f + 0.5f);
        CheckTrue("mb/no overlap", mb.ItemRect(1).x >= mb.ItemRect(0).R() - 0.01f);
    }

    // ---- 13. TabView：只排选中的那份内容，其余摆成空 ----
    {
        TabView tv;
        tv.AttachTheme(&theme);
        tv.AddTab(L"一");
        tv.AddTab(L"二");
        tv.AddTab(L"三");

        auto* c0 = new Fixed(120.f, 60.f);
        auto* c1 = new Fixed(120.f, 60.f);
        tv.SetContent(0, c0);
        tv.SetContent(1, c1);
        tv.SetSelectedIndex(0);

        tv.Measure(Size{ 480.f, 300.f }, &r);
        tv.Arrange(Rect(0.f, 0.f, 480.f, 300.f));

        CheckTrue("tv/tabs", tv.TabCount() == 3);
        CheckTrue("tv/tab order", tv.TabRect(1).x >= tv.TabRect(0).R());
        CheckTrue("tv/selected content laid", !c0->Bounds().Empty());
        CheckTrue("tv/unselected collapsed", c1->Bounds().Empty());
        CheckTrue("tv/content under tabs",
                  c0->Bounds().y >= tv.TabRect(0).B() - 0.5f);

        tv.SetSelectedIndex(1);
        CheckTrue("tv/switch", !c1->Bounds().Empty() && c0->Bounds().Empty());

        tv.RemoveTab(0);
        CheckTrue("tv/remove", tv.TabCount() == 2 && tv.SelectedIndex() == 0);

        // 关到空也得出得来，不能崩
        tv.RemoveTab(0);
        tv.RemoveTab(0);
        CheckTrue("tv/empty", tv.TabCount() == 0 && tv.SelectedIndex() == -1);
    }

    // ---- 14. CommandBarFlyout：放不下就收进 "…" ----
    {
        CommandBarFlyout cb;
        cb.AttachTheme(&theme);
        for (int i = 0; i < 6; ++i) cb.AddCommand(L"命令", 0, nullptr);

        Size s = cb.Measure(Size{ 800.f, 60.f }, &r);
        // 6 个 40 宽 + 5 个 2 间隙 + 左右各 4 内边距
        Check("cb/wide w", s.w, 6.f * 40.f + 5.f * 2.f + 8.f);

        cb.Arrange(Rect(0.f, 0.f, 700.f, 48.f));
        Check("cb/all shown", (float)cb.HiddenCount(), 0.f);

        cb.Arrange(Rect(0.f, 0.f, 180.f, 48.f));
        // 172 内容宽，去掉 "…" 32 + 2 后能放 3 个
        Check("cb/hidden", (float)cb.HiddenCount(), 3.f);

        cb.Arrange(Rect(0.f, 0.f, 180.f, 60.f));
        CheckTrue("cb/button size", std::fabs(cb.Children()[0]->Bounds().w - 40.f) <= 0.5f);
    }

    // ---- 8. 禁用：不接指针、不给手型 ----
    {
        auto* btn = new Button();
        btn->SetText(L"确定");
        CheckTrue("disabled off -> accepts pointer", btn->AcceptsPointer());
        CheckTrue("disabled off -> interactive", btn->Interactive());
        btn->SetStateBit(ControlState::Disabled, true);
        CheckTrue("disabled on -> rejects pointer", !btn->AcceptsPointer());
        CheckTrue("disabled on -> Disabled()", btn->Disabled());

        // 文字类控件本来就不接指针，禁不禁用都不接
        auto* txt = new Text();
        CheckTrue("text never accepts pointer", !txt->AcceptsPointer());
        delete btn;
        delete txt;
    }

    // ---- 出图：三个控件并排画一帧，肉眼复核 ----
    {
        auto* page = new StackPanel();
        page->AttachTheme(&theme);
        page->SetGap(16.f);
        page->SetPadding(Insets(20.f));

        auto* ex1 = new Expander();
        ex1->SetHeader(L"外观与密度");
        ex1->SetContent(new Fixed(760.f, 96.f));
        ex1->SetIsExpanded(true);
        page->AddChild(ex1);

        auto* ex2 = new Expander();
        ex2->SetHeader(L"高级：渲染后端");
        page->AddChild(ex2);

        auto* bc1 = new BreadcrumbBar();
        bc1->SetItems({ L"此电脑", L"文档", L"XGStudio", L"demo", L"gallery.cpp" });
        page->AddChild(bc1);

        auto* bc2 = new BreadcrumbBar();
        bc2->SetItems({ L"此电脑", L"文档", L"XGStudio-cpp-UI-Pro", L"include", L"xgui",
                        L"components", L"Expander.h" });
        page->AddChild(bc2);

        auto* sb1 = new SelectorBar();
        for (const wchar_t* t : { L"概览", L"活动记录", L"设置" }) sb1->AddItem(t);
        sb1->SetSelected(1);
        page->AddChild(sb1);

        auto* sb2 = new SelectorBar();
        sb2->SetEqualWidth(true);
        for (const wchar_t* t : { L"日", L"周", L"月" }) sb2->AddItem(t);
        page->AddChild(sb2);

        page->Measure(Size{ 800.f, 1e6f }, &r);
        page->Arrange(Rect(20.f, 20.f, 800.f, 500.f));

        DrawList dl;
        dl.FillRect(Rect(0.f, 0.f, 880.f, 560.f), Color::Hex(0xFFF3F3F3));
        page->Paint(r, dl, page->Style());
        r.Draw(dl, r.ClientRect());
        r.SavePng(L"structure.png");
    }

    printf("structure check: %d pass, %d fail\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 2;
}
