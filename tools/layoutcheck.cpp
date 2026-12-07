// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 布局自检：不创建窗口，断言 Panel / StackPanel / Grid / WrapPanel / Canvas
// 的期望尺寸、子控件矩形、跨行跨列、gap 与 padding 的数值，最后出一张 PNG。
//
// 用 Fixed（固定尺寸的假控件）而不是 Button，数值才和字体无关，
// 断言能写死。

#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"

#include "xgui/Panel.h"
#include "xgui/components/Panels.h"
#include "xgui/components/StackPanel.h"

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
    printf("FAIL %-42s got=%.2f want=%.2f\n", what, got, want);
}

// 固定尺寸的假控件：不碰字体，Measure 直接返回给定尺寸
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
        dl.FillRound(rect_, 4.f, Color::Hex(0xFFCFE6FF));
        dl.StrokeRound(rect_, 4.f, 1.f, Color::Hex(0xFF5AA0E6));
    }

private:
    float w_ = 0.f;
    float h_ = 0.f;
};

} // namespace

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Renderer r;
    if (!r.InitOffscreen(900, 620, 96.f)) {
        printf("renderer init failed\n");
        return 1;
    }
    Theme theme;
    ApplyFluent2(theme);

    // ---- 1. StackPanel 垂直：3 项 + gap ----
    {
        StackPanel sp;
        sp.AttachTheme(&theme);
        sp.SetGap(10.f);
        const Size want{ 200.f, 1e6f };
        Size got = sp.Measure(want, &r);
        Check("stack/v empty h", got.h, 0.f);
        sp.AddChild(new Fixed(50.f, 20.f));
        sp.AddChild(new Fixed(80.f, 20.f));
        sp.AddChild(new Fixed(30.f, 20.f));
        got = sp.Measure(want, &r);
        Check("stack/v height", got.h, 80.f);   // 20*3 + 10*2
        Check("stack/v width fills", got.w, 200.f);
        sp.Arrange(Rect(10.f, 20.f, 200.f, 80.f));
        Check("stack/v child1 y", sp.Children()[0]->Bounds().y, 20.f);
        Check("stack/v child2 y", sp.Children()[1]->Bounds().y, 50.f);
        Check("stack/v child3 y", sp.Children()[2]->Bounds().y, 80.f);
        Check("stack/v child width", sp.Children()[1]->Bounds().w, 200.f);
    }

    // ---- 2. StackPanel 水平：宽度按内容，高度取最高 ----
    {
        StackPanel sp;
        sp.AttachTheme(&theme);
        sp.SetOrientation(StackPanel::Orientation::Horizontal);
        sp.SetGap(10.f);
        sp.AddChild(new Fixed(30.f, 20.f));
        sp.AddChild(new Fixed(40.f, 24.f));
        sp.AddChild(new Fixed(50.f, 16.f));
        const Size got = sp.Measure(Size{ 1e6f, 1e6f }, &r);
        Check("stack/h width", got.w, 140.f);   // 30+40+50 + 10*2
        Check("stack/h height", got.h, 24.f);
        sp.Arrange(Rect(0.f, 0.f, 140.f, 24.f));
        Check("stack/h child2 x", sp.Children()[1]->Bounds().x, 40.f);
        Check("stack/h child3 x", sp.Children()[2]->Bounds().x, 90.f);
    }

    // ---- 3. Panel 基类：padding 只影响内容区 ----
    {
        StackPanel sp;   // 借 StackPanel 验证基类那层：padding 加在 Measure 外层
        sp.AttachTheme(&theme);
        sp.SetPadding(Insets(8.f));
        sp.SetGap(0.f);
        sp.AddChild(new Fixed(40.f, 40.f));
        const Size got = sp.Measure(Size{ 200.f, 1e6f }, &r);
        Check("panel/padding height", got.h, 56.f);   // 40 + 8*2
        sp.Arrange(Rect(0.f, 0.f, 200.f, 56.f));
        Check("panel/inner x", sp.Children()[0]->Bounds().x, 8.f);
        Check("panel/inner y", sp.Children()[0]->Bounds().y, 8.f);
        Check("panel/inner w", sp.Children()[0]->Bounds().w, 184.f);   // 200 - 16
    }

    // ---- 4. Grid：100,*,auto + gap ----
    Grid grid;
    grid.AttachTheme(&theme);
    grid.SetColumns("100,*,auto");
    grid.SetRows("auto");
    grid.SetGap(8.f, 0.f);
    auto* g0 = new Fixed(10.f, 20.f);
    auto* g1 = new Fixed(10.f, 20.f);
    auto* g2 = new Fixed(60.f, 20.f);   // 决定 auto 列宽
    grid.AddChild(g0);
    grid.AddChild(g1);
    grid.AddChild(g2);
    grid.SetCell(g0, 0, 0);
    grid.SetCell(g1, 0, 1);
    grid.SetCell(g2, 0, 2);
    {
        const Size got = grid.Measure(Size{ 400.f, 1e6f }, &r);
        Check("grid/measure width", got.w, 400.f);
        Check("grid/col0 pixel", grid.ColumnWidth(0), 100.f);
        // star = 400 - 100(pixel) - 60(auto) - 8*2(gap)
        Check("grid/col1 star", grid.ColumnWidth(1), 224.f);
        Check("grid/col2 auto", grid.ColumnWidth(2), 60.f);
        Check("grid/row0 height", grid.RowHeight(0), 20.f);
    }
    grid.Arrange(Rect(0.f, 0.f, 400.f, 20.f));
    Check("grid/cell0 x", g0->Bounds().x, 0.f);
    Check("grid/cell1 x", g1->Bounds().x, 108.f);   // 100 + 8
    Check("grid/cell2 x", g2->Bounds().x, 340.f);   // 108 + 224 + 8

    // ---- 5. Grid 跨列：宽 = 前两列 + 中间那个 gap ----
    {
        Grid g2p;
        g2p.AttachTheme(&theme);
        g2p.SetColumns("100,*,auto");
        g2p.SetRows("auto");
        g2p.SetGap(8.f, 0.f);
        auto* wide = new Fixed(10.f, 20.f);
        auto* tail = new Fixed(60.f, 20.f);
        g2p.AddChild(wide);
        g2p.AddChild(tail);
        g2p.SetCell(wide, 0, 0, 1, 2);
        g2p.SetCell(tail, 0, 2);
        g2p.Measure(Size{ 400.f, 1e6f }, &r);
        g2p.Arrange(Rect(0.f, 0.f, 400.f, 20.f));
        Check("grid/span width", wide->Bounds().w, 332.f);   // 100 + 8 + 224
    }

    // ---- 6. Grid 星轨道平分 ----
    {
        Grid g3;
        g3.AttachTheme(&theme);
        g3.SetColumns("*,**");          // 解析器把 `**` 当权重 1 的星（非法写法也不炸）
        g3.SetRows("*");
        auto* a = new Fixed(10.f, 10.f);
        auto* b = new Fixed(10.f, 10.f);
        g3.AddChild(a);
        g3.AddChild(b);
        g3.SetCell(a, 0, 0);
        g3.SetCell(b, 0, 1);
        g3.Measure(Size{ 200.f, 100.f }, &r);
        g3.Arrange(Rect(0.f, 0.f, 200.f, 100.f));
        Check("grid/star1 width", a->Bounds().w, 100.f);
        Check("grid/star2 width", b->Bounds().w, 100.f);
        Check("grid/star row height", a->Bounds().h, 100.f);
    }

    // ---- 7. WrapPanel：250 宽，100 一项，gap 10 ----
    {
        WrapPanel wp;
        wp.AttachTheme(&theme);
        wp.SetGap(10.f, 10.f);
        for (int i = 0; i < 5; ++i) wp.AddChild(new Fixed(100.f, 30.f));
        const Size got = wp.Measure(Size{ 250.f, 1e6f }, &r);
        // 每行 2 个（100+10+100=210 <= 250；第三个会到 320 > 250）
        Check("wrap/width", got.w, 210.f);
        Check("wrap/height", got.h, 110.f);   // 3 行 * 30 + 2 * 10
        wp.Arrange(Rect(0.f, 0.f, 250.f, 150.f));
        Check("wrap/item1 y", wp.Children()[1]->Bounds().y, 0.f);
        Check("wrap/item2 x", wp.Children()[2]->Bounds().x, 0.f);
        Check("wrap/item2 y", wp.Children()[2]->Bounds().y, 40.f);
        Check("wrap/item3 y", wp.Children()[3]->Bounds().y, 40.f);
        Check("wrap/item4 y", wp.Children()[4]->Bounds().y, 80.f);
    }

    // ---- 8. Canvas：尺寸取右下角，位置加内容区原点 ----
    {
        Canvas cv;
        cv.AttachTheme(&theme);
        cv.SetPadding(Insets(5.f));
        auto* a = new Fixed(50.f, 30.f);
        auto* b = new Fixed(40.f, 20.f);
        cv.AddChild(a);
        cv.AddChild(b);
        cv.SetPosition(a, 10.f, 20.f);
        cv.SetPosition(b, 100.f, 5.f);
        const Size got = cv.Measure(Size{ 1e6f, 1e6f }, &r);
        Check("canvas/width", got.w, 150.f);    // 100 + 40 + 5*2
        Check("canvas/height", got.h, 60.f);    // 20 + 30 + 5*2
        cv.Arrange(Rect(0.f, 0.f, 150.f, 60.f));
        Check("canvas/a x", a->Bounds().x, 15.f);
        Check("canvas/a y", a->Bounds().y, 25.f);
        Check("canvas/b x", b->Bounds().x, 105.f);
        Check("canvas/b y", b->Bounds().y, 10.f);
    }

    // ---- 9. 嵌套：Grid 里放 StackPanel，坐标必须一层层加上去 ----
    {
        Grid outer;
        outer.AttachTheme(&theme);
        outer.SetColumns("120,auto");
        outer.SetRows("auto");
        outer.SetGap(8.f, 0.f);
        auto* sp = new StackPanel();
        sp->SetOrientation(StackPanel::Orientation::Horizontal);
        sp->SetGap(6.f);
        sp->AddChild(new Fixed(20.f, 10.f));   // 指向 sp 自己的子控件
        sp->AddChild(new Fixed(20.f, 10.f));
        outer.AddChild(sp);
        outer.SetCell(sp, 0, 1);
        outer.Measure(Size{ 400.f, 1e6f }, &r);
        outer.Arrange(Rect(20.f, 30.f, 400.f, 10.f));
        // sp 起点 = 20 + 120 + 8 = 148
        Check("nest/sp x", sp->Bounds().x, 148.f);
        Check("nest/sp child1 x", sp->Children()[0]->Bounds().x, 148.f);
        Check("nest/sp child2 x", sp->Children()[1]->Bounds().x, 174.f);   // +20+6
        Check("nest/sp child y", sp->Children()[1]->Bounds().y, 30.f);
        // 深层命中：点在第二个子控件上，要钻到它，而不是停在 sp
        Control* hit = outer.HitChild(Point(180.f, 35.f));
        Check("nest/hit depth", hit == sp->Children()[1] ? 1.f : 0.f, 1.f);
    }

    // ---- 10. FlexPanel：居中挤一排 + grow 吃满剩余 ----
    {
        FlexPanel fx;
        fx.AttachTheme(&theme);
        fx.SetDirection(FlexPanel::Direction::Row);
        fx.SetJustify(FlexPanel::Justify::Center);
        fx.SetAlign(FlexPanel::Align::Start);
        fx.SetGap(10.f, 0.f);
        for (int i = 0; i < 3; ++i) fx.AddChild(new Fixed(60.f, 20.f));
        const Size got = fx.Measure(Size{ 300.f, 100.f }, &r);
        Check("flex/width", got.w, 200.f);    // 60*3 + 10*2
        Check("flex/height", got.h, 20.f);
        fx.Arrange(Rect(0.f, 0.f, 300.f, 100.f));
        Check("flex/center x0", fx.Children()[0]->Bounds().x, 50.f);    // (300-200)/2
        Check("flex/center x1", fx.Children()[1]->Bounds().x, 120.f);
        Check("flex/center x2", fx.Children()[2]->Bounds().x, 190.f);
    }
    {
        FlexPanel fx;
        fx.AttachTheme(&theme);
        fx.SetDirection(FlexPanel::Direction::Row);
        fx.SetJustify(FlexPanel::Justify::Start);
        fx.SetAlign(FlexPanel::Align::Start);
        fx.SetGap(10.f, 0.f);
        auto* a = new Fixed(60.f, 20.f);
        auto* b = new Fixed(60.f, 20.f);
        fx.AddChild(a);
        fx.AddChild(b);
        fx.SetGrow(b, 1.f);
        const Size got = fx.Measure(Size{ 300.f, 100.f }, &r);
        Check("flex/grow width", got.w, 300.f);    // 剩余 170 全给 b
        fx.Arrange(Rect(0.f, 0.f, 300.f, 100.f));
        Check("flex/grow a x", a->Bounds().x, 0.f);
        Check("flex/grow a w", a->Bounds().w, 60.f);
        Check("flex/grow b x", b->Bounds().x, 70.f);
        Check("flex/grow b w", b->Bounds().w, 230.f);   // 60 + 170
    }
    {
        // 换行：250 宽放 3 个 100 宽 → 每行 2 个，两行
        FlexPanel fx;
        fx.AttachTheme(&theme);
        fx.SetDirection(FlexPanel::Direction::Row);
        fx.SetWrap(FlexPanel::Wrap::Wrap);
        fx.SetAlign(FlexPanel::Align::Start);
        fx.SetGap(10.f, 8.f);
        for (int i = 0; i < 3; ++i) fx.AddChild(new Fixed(100.f, 20.f));
        const Size got = fx.Measure(Size{ 250.f, 1e6f }, &r);
        Check("flex/wrap width", got.w, 210.f);
        Check("flex/wrap height", got.h, 48.f);   // 20 + 8 + 20
        fx.Arrange(Rect(0.f, 0.f, 250.f, 60.f));
        Check("flex/wrap item2 x", fx.Children()[2]->Bounds().x, 0.f);
        Check("flex/wrap item2 y", fx.Children()[2]->Bounds().y, 28.f);
    }

    // ---- 11. MasonryPanel：最矮列优先，列宽均分 ----
    {
        MasonryPanel ms;
        ms.AttachTheme(&theme);
        ms.SetColumns(3);
        ms.SetGap(12.f, 12.f);
        for (float h : { 40.f, 60.f, 30.f, 50.f }) ms.AddChild(new Fixed(40.f, h));
        const Size got = ms.Measure(Size{ 300.f, 1e6f }, &r);
        // colW = (300 - 12*2) / 3 = 92
        Check("masonry/cols", (float)ms.ActualColumns(), 3.f);
        Check("masonry/width", got.w, 300.f);
        Check("masonry/height", got.h, 92.f);   // 最高列 104 - 末尾 gap
        ms.Arrange(Rect(0.f, 0.f, 300.f, 92.f));
        const auto& ch = ms.Children();
        Check("masonry/i0 x", ch[0]->Bounds().x, 0.f);
        Check("masonry/i0 y", ch[0]->Bounds().y, 0.f);
        Check("masonry/i0 w", ch[0]->Bounds().w, 92.f);
        Check("masonry/i1 x", ch[1]->Bounds().x, 104.f);   // 92 + 12
        Check("masonry/i1 y", ch[1]->Bounds().y, 0.f);
        Check("masonry/i2 x", ch[2]->Bounds().x, 208.f);
        Check("masonry/i2 y", ch[2]->Bounds().y, 0.f);
        // 第四项塞进最矮的第三列（30 + 12 = 42）
        Check("masonry/i3 x", ch[3]->Bounds().x, 208.f);
        Check("masonry/i3 y", ch[3]->Bounds().y, 42.f);
    }

    // ---- 11b. Viewbox：原始尺寸排、绘制时整体缩放 ----
    {
        Viewbox vb;
        vb.AttachTheme(&theme);
        vb.AddChild(new Fixed(100.f, 40.f));

        Size got = vb.Measure(Size{ 1e6f, 1e6f }, &r);
        Check("viewbox/unbounded w", got.w, 100.f);
        Check("viewbox/unbounded h", got.h, 40.f);

        // 可用空间只有一半：Measure 只缩不放，返回 50x20
        got = vb.Measure(Size{ 50.f, 50.f }, &r);
        Check("viewbox/shrink w", got.w, 50.f);
        Check("viewbox/shrink h", got.h, 20.f);

        // 给一个 200x200 的格子：等比放到 2 倍（min(200/100, 200/40)）
        vb.Arrange(Rect(0.f, 0.f, 200.f, 200.f));
        Check("viewbox/scale x", vb.ScaleX(), 2.f);
        Check("viewbox/scale y", vb.ScaleY(), 2.f);
        Check("viewbox/natural w", vb.NaturalSize().w, 100.f);
    }

    // ---- 11c. Grid 轨道 min/max：夹住之后余量回头再分 ----
    {
        Grid gm;
        gm.AttachTheme(&theme);
        gm.SetColumns("*,*,*");
        gm.SetGap(0.f, 0.f);
        gm.SetColumnSize(1, 0.f, 96.f);
        for (int i = 0; i < 3; ++i) {
            auto* c = new Fixed(10.f, 10.f);
            gm.AddChild(c);
            gm.SetCell(c, 0, i);
        }
        gm.Measure(Size{ 300.f, 100.f }, &r);
        gm.Arrange(Rect(0.f, 0.f, 300.f, 100.f));
        Check("grid/max clamp mid", gm.ColumnWidth(1), 96.f);
        Check("grid/max residue left", gm.ColumnWidth(0), 102.f);
        Check("grid/max residue right", gm.ColumnWidth(2), 102.f);

        Grid gm2;
        gm2.AttachTheme(&theme);
        gm2.SetColumns("*,*");
        gm2.SetGap(0.f, 0.f);
        gm2.SetColumnSize(0, 200.f, 0.f);
        for (int i = 0; i < 2; ++i) {
            auto* c = new Fixed(10.f, 10.f);
            gm2.AddChild(c);
            gm2.SetCell(c, 0, i);
        }
        gm2.Measure(Size{ 300.f, 100.f }, &r);
        gm2.Arrange(Rect(0.f, 0.f, 300.f, 100.f));
        Check("grid/min clamp left", gm2.ColumnWidth(0), 200.f);
        Check("grid/min residue right", gm2.ColumnWidth(1), 100.f);
    }

    // ---- 12. 出一张图，肉眼确认没摆歪 ----
    {
        Grid page;
        page.AttachTheme(&theme);
        page.SetColumns("1*,1*");
        page.SetRows("auto,auto,auto,auto,auto");
        page.SetGap(16.f, 16.f);
        page.SetPadding(Insets(16.f));

        auto* cardA = new StackPanel();
        cardA->SetCard(true);
        cardA->SetGap(6.f);
        cardA->SetPadding(Insets(12.f));
        cardA->AddChild(new Fixed(80.f, 12.f));
        cardA->AddChild(new Fixed(120.f, 12.f));
        cardA->AddChild(new Fixed(60.f, 12.f));

        auto* cardB = new WrapPanel();
        cardB->SetGap(8.f, 8.f);
        for (int i = 0; i < 7; ++i) cardB->AddChild(new Fixed(56.f, 32.f));

        auto* cardC = new Canvas();
        auto* ca = new Fixed(80.f, 40.f);
        auto* cb = new Fixed(40.f, 24.f);
        cardC->AddChild(ca);
        cardC->AddChild(cb);
        cardC->SetPosition(ca, 0.f, 0.f);
        cardC->SetPosition(cb, 100.f, 48.f);

        auto* cardD = new Grid();
        cardD->SetColumns("60,*");
        cardD->SetRows("auto,auto");
        cardD->SetGap(8.f, 8.f);
        cardD->AddChild(new Fixed(10.f, 24.f));
        cardD->SetCell(cardD->Children().back(), 0, 0);
        cardD->AddChild(new Fixed(10.f, 24.f));
        cardD->SetCell(cardD->Children().back(), 1, 1);

        page.AddChild(cardA);
        page.AddChild(cardB);
        page.AddChild(cardC);
        page.AddChild(cardD);
        page.SetCell(cardA, 0, 0);
        page.SetCell(cardB, 0, 1);
        page.SetCell(cardC, 1, 0);
        page.SetCell(cardD, 1, 1);

        auto* cardE = new MasonryPanel();
        cardE->SetCard(true);
        cardE->SetColumns(4);
        cardE->SetGap(10.f, 10.f);
        cardE->SetPadding(Insets(12.f));
        for (float h : { 34.f, 52.f, 40.f, 62.f, 28.f, 46.f })
            cardE->AddChild(new Fixed(40.f, h));

        auto* cardF = new FlexPanel();
        cardF->SetCard(true);
        cardF->SetDirection(FlexPanel::Direction::Row);
        cardF->SetJustify(FlexPanel::Justify::Start);
        cardF->SetAlign(FlexPanel::Align::Center);
        cardF->SetGap(8.f, 8.f);
        cardF->SetPadding(Insets(12.f));
        for (int i = 0; i < 4; ++i) {
            auto* chip = new Fixed(40.f, 18.f + (float)i * 4.f);
            cardF->AddChild(chip);
            if (i == 3) cardF->SetGrow(chip, 1.f);
        }

        page.AddChild(cardE);
        page.AddChild(cardF);
        page.SetCell(cardE, 2, 0, 1, 2);
        page.SetCell(cardF, 3, 0, 1, 2);

        auto* cardG = new Viewbox();
        cardG->SetCard(true);
        cardG->SetStretch(Viewbox::Stretch::Uniform);
        cardG->SetPadding(Insets(12.f));
        {
            auto* vbi = new StackPanel();
            vbi->SetGap(6.f);
            vbi->AddChild(new Fixed(90.f, 12.f));
            vbi->AddChild(new Fixed(56.f, 8.f));
            cardG->AddChild(vbi);
        }

        page.AddChild(cardG);
        page.SetCell(cardG, 4, 0, 1, 2);

        page.Measure(Size{ 700.f, 1e6f }, &r);
        page.Arrange(Rect(24.f, 24.f, 700.f, 520.f));

        DrawList dl;
        dl.FillRect(Rect(0.f, 0.f, 900.f, 620.f), Color::Hex(0xFFF3F3F3));
        page.Paint(r, dl, page.Style());
        r.Draw(dl, r.ClientRect());
        r.SavePng(L"layout.png");

        // Viewbox 卡是空的还是挺热闹，光看断言看不出来：数一下它出了几条命令
        DrawList probe;
        static_cast<Control*>(cardG)->Paint(r, probe, cardG->Style());
        Check("viewbox/emits cmds", (float)probe.cmds.size(), 12.f, 0.1f);
    }

    printf("layout check: %d pass, %d fail\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 2;
}
