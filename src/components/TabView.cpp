// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/TabView.h"

#include "xgui/Shapes.h"

#include "Support.h"

#include <algorithm>

namespace xgui {
namespace {
const std::wstring kEmptyHeader;
}

TabView::TabView() : Panel("tabview") {
    spec_.size = 12.f;
    spec_.weight = 400;
    spec_.align = 0;
    A11y().role = "tabview";
}

TabView::~TabView() {
    for (Tab& t : tabs_) {
        if (t.content) {
            DetachChild(t.content);
            delete t.content;
            t.content = nullptr;
        }
    }
    tabs_.clear();
}

void TabView::DropContent(Control* c) {
    if (!c) return;
    DetachChild(c);
    delete c;
}

// ---------------------------------------------------------------- 标签增删

int TabView::AddTab(std::wstring header, uint32_t glyph) {
    Tab t;
    t.header = std::move(header);
    t.glyph = glyph;
    tabs_.push_back(std::move(t));
    const int idx = (int)tabs_.size() - 1;
    if (selected_ < 0) selected_ = idx;
    RefreshContents();
    Invalidate();
    return idx;
}

void TabView::RemoveTab(int i) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    DropContent(tabs_[(size_t)i].content);
    tabs_.erase(tabs_.begin() + i);
    if (tabs_.empty()) {
        selected_ = -1;
    } else if (selected_ > i) {
        --selected_;
    } else if (selected_ == i) {
        selected_ = (std::min)(i, (int)tabs_.size() - 1);
    }
    hot_ = hotClose_ = -1;
    pressed_ = -1;
    RefreshContents();
    Invalidate();
}

void TabView::ClearTabs() {
    for (Tab& t : tabs_) DropContent(t.content);
    tabs_.clear();
    selected_ = -1;
    hot_ = hotClose_ = -1;
    pressed_ = -1;
    xOffset_ = 0.f;
    Invalidate();
}

const std::wstring& TabView::Header(int i) const {
    if (i < 0 || i >= (int)tabs_.size()) return kEmptyHeader;
    return tabs_[(size_t)i].header;
}

void TabView::SetHeader(int i, std::wstring h) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    tabs_[(size_t)i].header = std::move(h);
    tabs_[(size_t)i].w = 0.f;   // 下次量的时候重算
    Invalidate();
}

void TabView::SetTabIcon(int i, uint32_t glyph) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    tabs_[(size_t)i].glyph = glyph;
    tabs_[(size_t)i].w = 0.f;
    Invalidate();
}

void TabView::SetTabClosable(int i, bool on) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    tabs_[(size_t)i].closable = on;
    tabs_[(size_t)i].w = 0.f;
    Invalidate();
}

bool TabView::TabClosable(int i) const {
    if (i < 0 || i >= (int)tabs_.size()) return false;
    return tabs_[(size_t)i].closable;
}

Control* TabView::Content(int i) const {
    if (i < 0 || i >= (int)tabs_.size()) return nullptr;
    return tabs_[(size_t)i].content;
}

void TabView::SetContent(int i, Control* c) {
    if (i < 0 || i >= (int)tabs_.size()) {
        delete c;
        return;
    }
    Tab& t = tabs_[(size_t)i];
    if (t.content == c) return;
    DropContent(t.content);
    t.content = c;
    if (c) AddChild(c);   // 归本容器所有，主题/指针/动画走 Panel 那套
    RefreshContents();
    Invalidate();
}

void TabView::RefreshContents() {
    // 未选中的内容摆成空矩形：Panel::Paint 跳过空 Bounds，点也点不到
    for (size_t i = 0; i < tabs_.size(); ++i) {
        Control* c = tabs_[i].content;
        if (!c) continue;
        if ((int)i != selected_) c->Arrange(Rect());
    }
}

void TabView::SetSelectedIndex(int i) {
    if (tabs_.empty()) {
        selected_ = -1;
        return;
    }
    i = (int)Clampf((float)i, 0.f, (float)tabs_.size() - 1);
    if (i == selected_) return;
    selected_ = i;
    RefreshContents();
    if (!tabsRect_.Empty()) {
        MeasureTabs(nullptr);   // 选中态带叉位，宽度会变
        LayoutTabs(tabsRect_.w);
    }
    InvalidateChildLayout(nullptr);
    EnsureVisible(i);
    Invalidate();
    if (onSelect_) onSelect_(selected_);
}

void TabView::MoveTab(int from, int to) {
    if (from < 0 || from >= (int)tabs_.size()) return;
    to = (int)Clampf((float)to, 0.f, (float)tabs_.size() - 1);
    if (from == to) return;
    Tab t = std::move(tabs_[(size_t)from]);
    tabs_.erase(tabs_.begin() + from);
    tabs_.insert(tabs_.begin() + to, std::move(t));
    // 选中项跟着走，不然重排之后选中的是别人
    if (selected_ == from) selected_ = to;
    else if (from < selected_ && to >= selected_) --selected_;
    else if (from > selected_ && to <= selected_) ++selected_;
    if (!tabsRect_.Empty()) {
        MeasureTabs(nullptr);
        LayoutTabs(tabsRect_.w);
    }
    Invalidate();
}

void TabView::SetAllowAddTab(bool on) {
    allowAdd_ = on;
    Invalidate();
}

void TabView::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    // 照 WinUI TabView 的语义：未选中用次要文字色 + 透明底，选中用主文字色 + 三级实底，
    // 强调色只体现在别处，标签本身不沾 accent
    fg_ = s.ColorOf("tabview.fg", Color::Hex(0xFF5C5C5C));
    fgSel_ = s.ColorOf("tabview.fg.selected", Color::Hex(0xFF1B1B1B));
    hoverBg_ = s.ColorOf("tabview.bg.hover", Color::Hex(0x0A000000));
    pressBg_ = s.ColorOf("tabview.bg.press", Color::Hex(0x06000000));
    selBg_ = s.ColorOf("tabview.bg.selected", Color::Hex(0xFFF9F9F9));
    headerBg_ = s.ColorOf("tabview.header.bg", Color::Hex(0x00000000));
    stroke_ = s.ColorOf("tabview.stroke", Color::Hex(0xFFE5E5E5));
    sep_ = s.ColorOf("tabview.separator", Color::Hex(0x14000000));
    closeFg_ = s.ColorOf("tabview.close.fg", Color::Hex(0xFF1B1B1B));
    closeHoverBg_ = s.ColorOf("tabview.close.bg.hover", Color::Hex(0x0A000000));
    addFg_ = s.ColorOf("tabview.add.fg", Color::Hex(0xFF1B1B1B));
    tabH_ = s.Number("tabview.tab.height", tabH_);
    headerPad_ = s.Number("tabview.header.padding", headerPad_);
    tabPadL_ = s.Number("tabview.tab.padl", tabPadL_);
    tabPadR_ = s.Number("tabview.tab.padr", tabPadR_);
    closeW_ = s.Number("tabview.close.size", closeW_);
    closeIcon_ = s.Number("tabview.close.icon", closeIcon_);
    iconSize_ = s.Number("tabview.icon.size", iconSize_);
    radius_ = s.Number("tabview.radius", radius_);
    spec_.size = s.Number("tabview.font.size", spec_.size);
    // 千万不能在这里把 t.w 清零：样式有可能在 Arrange 之后才来，
    // 清零以后又没人重新 MeasureTabs，标签就变成 0 宽，底色和关闭键全画不出来
}

// ---------------------------------------------------------------- 布局

void TabView::MeasureTabs(Renderer* renderer) {
    (void)renderer;
    // 标签都很短，按字宽估比问渲染器稳：TextBounds 会带出额外的排版余量，
    // 结果就是标签之间空一大块，连线也对不上
    for (size_t i = 0; i < tabs_.size(); ++i) {
        Tab& t = tabs_[i];
        float tw = 0.f;
        for (wchar_t c : t.header) tw += (c >= 0x2E80 ? 1.f : 0.56f) * spec_.size;
        // 叉位只在显形时占宽度：WinUI 是靠 Padding 切换做的，未选中不白占 32
        const bool showClose = t.closable && ((int)i == selected_ || (int)i == hot_);
        t.w = tabPadL_ + tw + (showClose ? tabPadR_ + closeW_ : tabPadR_);
        if (t.glyph) t.w += iconSize_ + 10.f;
        t.w = (std::max)(t.w, 48.f);
    }
}

void TabView::LayoutTabs(float availW) {
    // 标签之间不留缝：WinUI 是紧挨着，中间靠 1px 分隔线分
    float x = 0.f;
    for (Tab& t : tabs_) {
        t.x = x;
        x += t.w;
    }
    contentW_ = x;

    const float limit = (std::max)(0.f, availW - (allowAdd_ ? addW_ : 0.f));
    const float maxOff = (std::max)(0.f, contentW_ - limit);
    xOffset_ = Clampf(xOffset_, 0.f, maxOff);

    // 加号 32x24，底部对齐，左边留 3
    addRect_ = Rect(tabsRect_.x + contentW_ - xOffset_ + 3.f,
                    tabsRect_.B() - addH_, addW_, addH_);
}

void TabView::EnsureVisible(int i) {
    if (i < 0 || i >= (int)tabs_.size() || tabsRect_.Empty()) return;
    const float limit = (std::max)(0.f, tabsRect_.w - (allowAdd_ ? addW_ : 0.f));
    const Tab& t = tabs_[(size_t)i];
    if (t.x - xOffset_ < 0.f) {
        xOffset_ = t.x;
    } else if (t.x + t.w - xOffset_ > limit) {
        xOffset_ = t.x + t.w - limit;
    }
    const float maxOff = (std::max)(0.f, contentW_ - limit);
    xOffset_ = Clampf(xOffset_, 0.f, maxOff);
}

Size TabView::Measure(const Size& available, Renderer* renderer) {
    return Panel::Measure(available, renderer);
}

Size TabView::MeasureCore(const Size& available, Renderer* renderer) {
    MeasureTabs(renderer);

    float contentH = 200.f;
    if (selected_ >= 0 && selected_ < (int)tabs_.size() && tabs_[(size_t)selected_].content) {
        const float cw = available.w > 1e5f ? 640.f : (available.w > 0.f ? available.w : 640.f);
        const float ch = available.h > 1e5f ? 480.f : (std::max)(0.f, available.h - headerPad_ - tabH_);
        Size cs = ChildMeasure(tabs_[(size_t)selected_].content, Size{ cw, ch }, renderer);
        if (cs.h > 0.f) contentH = cs.h;
    }

    const float wantH = headerPad_ + tabH_ + contentH;
    float w = available.w > 1e5f || available.w <= 0.f ? 640.f : available.w;
    const float h = available.h > 0.f ? (std::min)(available.h, wantH) : wantH;
    return Size{ w, h };
}

void TabView::ArrangeCore(const Rect& inner) {
    // 标签栏 = 上方 8 留白 + 32 标签；内容从它下面开始
    const float headerH = (std::min)(headerPad_ + tabH_, inner.h);
    tabsRect_ = Rect(inner.x, inner.y, inner.w, headerH);
    LayoutTabs(inner.w);

    const Rect cr(inner.x, inner.y + headerH, inner.w,
                  (std::max)(0.f, inner.h - headerH));
    for (size_t i = 0; i < tabs_.size(); ++i) {
        Control* c = tabs_[i].content;
        if (!c) continue;
        c->Arrange((int)i == selected_ ? cr : Rect());
    }
}

Rect TabView::TabRect(int i) const {
    if (i < 0 || i >= (int)tabs_.size() || tabsRect_.Empty()) return Rect();
    const Tab& t = tabs_[(size_t)i];
    return Rect(tabsRect_.x + t.x - xOffset_, tabsRect_.y + headerPad_, t.w,
                (std::max)(0.f, tabsRect_.h - headerPad_));
}

int TabView::TabAt(const Point& p) const {
    if (!tabsRect_.Contains(p)) return -1;
    for (int i = 0; i < (int)tabs_.size(); ++i) {
        if (TabRect(i).Contains(p)) return i;
    }
    return -1;
}

int TabView::CloseAt(const Point& p) const {
    const int i = TabAt(p);
    // 叉只在选中/悬停时才存在，没显形的地方不能点
    if (i < 0 || !tabs_[(size_t)i].closable) return -1;
    if (i != selected_ && i != hot_) return -1;
    const Rect r = TabRect(i);
    const Rect cb(r.R() - tabPadR_ - closeW_, r.y, closeW_, r.h);
    return cb.Contains(p) ? i : -1;
}

bool TabView::AddRectAt(const Point& p) const {
    return allowAdd_ && addRect_.Contains(p);
}

// ---------------------------------------------------------------- 事件

void TabView::OnPointerDown(const Point& p) {
    if (Disabled()) return;
    const int close = CloseAt(p);
    pressedClose_ = close >= 0;
    pressed_ = close >= 0 ? close : TabAt(p);

    if (pressed_ < 0) {
        if (AddRectAt(p)) {
            if (onAdd_) onAdd_();
            return;
        }
        Panel::OnPointerDown(p);   // 落在内容区
        return;
    }

    dragFrom_ = pressedClose_ ? -1 : pressed_;
    dragTo_ = dragFrom_;
    dragStartX_ = p.x;
    dragging_ = false;
    SetStateBit(ControlState::Pressed, true);
    Invalidate();
}

void TabView::OnPointerMove(const Point& p) {
    if (Disabled()) return;

    if (pressed_ >= 0 && dragFrom_ >= 0) {
        if (!dragging_ && std::fabs(p.x - dragStartX_) > 6.f) dragging_ = true;
        if (dragging_) {
            // 落点：指针越过谁的半宽就插到谁后面
            const float local = p.x - tabsRect_.x + xOffset_;
            int to = (int)tabs_.size() - 1;
            for (int i = 0; i < (int)tabs_.size(); ++i) {
                if (local < tabs_[(size_t)i].x + tabs_[(size_t)i].w * 0.5f) {
                    to = i;
                    break;
                }
            }
            if (to != dragTo_) {
                dragTo_ = to;
                Invalidate();
            }
        }
        return;
    }

    const int close = CloseAt(p);
    const int t = TabAt(p);
    const int a = AddRectAt(p) ? -2 : -1;
    if (close != hotClose_ || t != hot_ || a != -1) {
        const bool reflow = (t != hot_);   // 换标签了：叉位要不要占宽得重算
        hotClose_ = close;
        hot_ = t;
        if (reflow) {
            MeasureTabs(nullptr);
            LayoutTabs(tabsRect_.w);
        }
        Invalidate();
    }
    if (t < 0) Panel::OnPointerMove(p);
}

void TabView::OnPointerUp(const Point& p) {
    const int i = pressed_;
    const bool wasClose = pressedClose_;
    const bool wasDragging = dragging_;
    const int to = dragTo_;
    pressed_ = -1;
    pressedClose_ = false;
    dragFrom_ = -1;
    dragging_ = false;
    SetStateBit(ControlState::Pressed, false);

    if (i < 0) {
        Panel::OnPointerUp(p);
        Invalidate();
        return;
    }

    if (wasClose) {
        if (i == CloseAt(p)) {
            if (onClose_) onClose_(i);
            else RemoveTab(i);
        }
        Invalidate();
        return;
    }

    if (wasDragging) {
        if (to != i) MoveTab(i, to);
    } else if (i == TabAt(p)) {
        SetSelectedIndex(i);
    }
    Invalidate();
}

void TabView::OnPointerLeave() {
    if (hot_ < 0 && hotClose_ < 0) return;
    const bool reflow = (hot_ >= 0);
    hot_ = hotClose_ = -1;
    if (reflow && !tabsRect_.Empty()) {
        MeasureTabs(nullptr);
        LayoutTabs(tabsRect_.w);
    }
    Invalidate();
}

bool TabView::OnWheel(const Point& p, float delta) {
    // 内容区滚轮先给内容（它自己会滚），标签栏上的滚轮横着推标签
    if (!tabsRect_.Contains(p)) return Panel::OnWheel(p, delta);
    const float limit = (std::max)(0.f, tabsRect_.w - (allowAdd_ ? addW_ : 0.f));
    const float maxOff = (std::max)(0.f, contentW_ - limit);
    if (maxOff <= 0.f) return false;
    const float next = Clampf(xOffset_ + delta * 48.f, 0.f, maxOff);
    if (std::fabs(next - xOffset_) < 0.01f) return false;
    xOffset_ = next;
    Invalidate();
    return true;
}

// ---------------------------------------------------------------- 绘制

void TabView::PaintCore(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (tabsRect_.Empty()) return;

    const bool dis = Disabled();

    // 标签栏坐在窗口壳色上（Mica / 壳底），内容区才是卡片：选中标签是卡片色，
    // 这块底一铺，选中项自然比周围"亮一档"跳出来
    if (headerBg_.a > 0) dl.FillRect(tabsRect_, headerBg_);

    // 底边那条卡边线先画：选中的标签是不透明实底、下沿不圆，会把它正好盖掉
    dl.FillRect(Rect(tabsRect_.x, tabsRect_.B() - 1.f, tabsRect_.w, 1.f), stroke_);

    // 标签栏整体裁切：溢出时标签不该画到内容区上去
    dl.PushClip(tabsRect_);

    for (int i = 0; i < (int)tabs_.size(); ++i) {
        const Tab& t = tabs_[(size_t)i];
        const Rect r = TabRect(i);
        if (r.R() < tabsRect_.x || r.x > tabsRect_.R()) continue;   // 滚出视口的不用画

        const bool sel = (i == selected_);
        const bool isHot = (i == hot_);
        const bool isDown = (i == pressed_ && !pressedClose_);

        // WinUI 的选中标签是"三级实底 + 只圆上面两个角"，不是底部划一条强调线
        if (sel) {
            dl.FillRound(r, radius_, selBg_);
            dl.FillRect(Rect(r.x, r.B() - radius_, r.w, radius_), selBg_);   // 下沿补直角
        } else if (isDown) {
            dl.FillRound(r, radius_, pressBg_);
        } else if (isHot) {
            dl.FillRound(r, radius_, hoverBg_);
        }

        float x = r.x + tabPadL_;
        if (t.glyph) {
            TextSpec g;
            g.family = renderer.FamilyOfFile(L"icons.ttf");
            if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
            g.size = iconSize_;
            g.align = 1;
            std::wstring ch(1, (wchar_t)t.glyph);
            uint32_t gh = renderer.AddText(ch, g, iconSize_ * 2.f);
            Rect gb = renderer.TextBounds(gh);
            dl.Text(gh, Rect(x, detail::CenterY(r, gb.h), iconSize_ * 1.3f, gb.h),
                    sel ? fgSel_ : (dis ? Color::Hex(0xFFBDBDBD) : fg_));
            x += iconSize_ + 10.f;
        }

        const bool showClose = t.closable && (sel || isHot);
        const float textW = (std::max)(
            0.f, r.w - (x - r.x) - tabPadR_ - (showClose ? closeW_ : 0.f));
        Color tc = dis ? Color::Hex(0xFFBDBDBD) : (sel ? fgSel_ : fg_);
        uint32_t th = renderer.AddText(t.header, spec_, textW);
        Rect tb = renderer.TextBounds(th);
        dl.Text(th, Rect(x, detail::CenterY(r, tb.h), textW, tb.h), tc);

        // 关闭键：宽 32 撑满标签高，只在选中或悬停时显形，省得整排叉号吵眼
        if (showClose) {
            const Rect cb(r.R() - tabPadR_ - closeW_, r.y, closeW_, r.h);
            const bool cHot = (i == hotClose_);
            if (cHot) {
                dl.FillRound(cb.Inflate(-4.f), 4.f, closeHoverBg_);
            }
            const float cx = cb.CX();
            const float cy = cb.CY();
            const float a = closeIcon_ * 0.28f;
            const Color cc = dis ? Color::Hex(0xFFBDBDBD) : closeFg_;
            dl.Line(Point(cx - a, cy - a), Point(cx + a, cy + a), 1.f, cc);
            dl.Line(Point(cx + a, cy - a), Point(cx - a, cy + a), 1.f, cc);
        }
    }

    // 选中标签底部两侧各画一段 4x4 的过渡弧：WinUI 靠它把底边线在标签两侧卷上去
    if (selected_ >= 0 && selected_ < (int)tabs_.size()) {
        const Rect r = TabRect(selected_);
        if (!r.Empty() && r.x >= tabsRect_.x - 1.f && r.R() <= tabsRect_.R() + 1.f) {
            dl.Arc(Point(r.x, r.B() - 4.f), 3.5f, 180.f, 90.f, 1.f, stroke_);
            dl.Arc(Point(r.R(), r.B() - 4.f), 3.5f, 270.f, 90.f, 1.f, stroke_);
        }
    }

    // 标签之间的 1px 分隔线：上下各让 8，选中标签两侧不画
    for (int i = 1; i < (int)tabs_.size(); ++i) {
        if (i - 1 == selected_ || i == selected_) continue;
        const float sx = TabRect(i).x;
        if (sx < tabsRect_.x || sx > tabsRect_.R()) continue;
        dl.FillRect(Rect(sx, tabsRect_.y + headerPad_ + 8.f, 1.f,
                         (std::max)(0.f, tabH_ - 16.f)),
                    sep_);
    }

    // 新建按钮：32x24，底部对齐
    if (allowAdd_) {
        const float cx = addRect_.CX();
        const float cy = addRect_.CY();
        const float a = 5.f;
        const Color ac = dis ? Color::Hex(0xFFBDBDBD) : addFg_;
        dl.Line(Point(cx - a, cy), Point(cx + a, cy), 1.2f, ac);
        dl.Line(Point(cx, cy - a), Point(cx, cy + a), 1.2f, ac);
    }

    dl.PopClip();
}

} // namespace xgui
