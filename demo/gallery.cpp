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
#include "xgui/components/Progress.h"
#include "xgui/components/AppBar.h"
#include "xgui/Materials/Acrylic/Acrylic.h"
#include "xgui/Materials/Mica/Mica.h"
#include "xgui/Materials/MicaAlt/MicaAlt.h"
#include "xgui/components/Tag.h"
#include "xgui/components/Text.h"
#include "xgui/components/Image.h"

#include "xgui/components/Button.h"
#include "xgui/components/Checkbox.h"
#include "xgui/components/Link.h"
#include "xgui/components/Radio.h"
#include "xgui/components/Switch.h"
#include "xgui/components/Slider.h"
#include "xgui/components/Input.h"
#include "xgui/components/Buttons.h"
#include "xgui/components/Fields.h"
#include "xgui/components/Pickers.h"
#include "xgui/components/Nav.h"
#include "xgui/components/ComboBox.h"
#include "xgui/components/Menu.h"
#include "xgui/Popup.h"
#include "xgui/components/ToolTip.h"
#include "xgui/components/MessageBar.h"
#include "xgui/components/Dialog.h"
#include "xgui/components/Popover.h"
#include "xgui/components/ScrollView.h"
#include "xgui/components/VirtualList.h"
#include "xgui/components/VirtualStack.h"
#include "xgui/components/StackPanel.h"
#include "xgui/components/Panels.h"
#include "xgui/components/Expander.h"
#include "xgui/components/BreadcrumbBar.h"
#include "xgui/components/SelectorBar.h"
#include "xgui/components/SectionPage.h"
#include "xgui/components/TitleBar.h"
#include "xgui/components/Paging.h"
#include "xgui/components/MenuBar.h"
#include "xgui/components/TabView.h"
#include "xgui/components/CommandBarFlyout.h"

#include <windows.h>
#include <windowsx.h>
#include <imm.h>

#include <algorithm>
#include <chrono>
#include <cwctype>
#include <functional>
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
    int page = 0;                 // 对应左导航的条目
    Control* focused = nullptr;   // 键盘焦点
    Control* pressedCtrl = nullptr;
    Rect dirtyAcc;                // 控件自报脏区的累加，消息循环末尾统一重绘
    float contentX = 240.f;       // 内容区左边距（导航宽 220 + 间隔）
    float contentW = 0.f;
    Nav* nav = nullptr;
    std::unique_ptr<Menu> menu;   // 第 4 页那个"更多操作"菜单，活过 Build
    // 第 3 页下拉按钮共用的菜单：同时只可能开一个，一份就够
    std::unique_ptr<Menu> popMenu;
    std::unique_ptr<ToolTip> tip; // 悬停提示（全局一个，复用它）
    Control* tipTarget = nullptr;
    // 当前的悬停控件。鼠标静止时系统偶尔会补一个假的 WM_MOUSELEAVE，
    // 光靠消息维护 hover 会"自己掉色"，主循环每帧拿真实光标位置再校正一次。
    Control* hoverCtrl = nullptr;
    float tipWait = 0.f;
    std::vector<std::pair<Control*, std::wstring>> tips;
    std::unique_ptr<Popover> popover;
    std::unique_ptr<Dialog> dialog;
    std::vector<int> hiddenBars;   // 被关掉的 MessageBar 下标（重建页面时跳过）
    bool needRebuild = false;      // 回调里不能直接 Build，控件正在执行自己的代码
    int pendingPage = -1;          // 延迟重建时要切的页（-1 = 不换页）
    // 内容区滚动：控件都是绝对坐标，这里记一份 Build 时的原始矩形，
    // 滚动只做整体平移，不重新走一遍布局（布局里有量字，代价不值当）。
    float scrollY = 0.f;
    float scrollTarget = 0.f;      // 平滑滚动追的目标，主循环按帧逼近
    float scrollMax = 0.f;
    std::vector<Rect> baseRects;
    // 不跟着宿主滚的控件（整页容器 SectionPage 自己会滚，页头已经搬进卡片了）
    std::vector<Control*> pinned;
    // 自绘标题栏：默认开（Fluent 的窗口本来就该自己画标题栏），XGUI_TITLEBAR=0 退回系统框。
    // 客户区顶上被标题栏吃掉 32，内容整体下移。只在 baseRects 里加，页面代码不用知道这件事。
    bool customFrame = true;
    float contentTop = 0.f;
    // 主内容卡片的顶边：标题栏下面留 8 的空隙，卡片从这里开始压下去。
    // 页头（大标题 + 副标题）现在在卡片里面，跟着内容一起滚。
    float cardTop = 0.f;
    // 窗口级滚动条：静息 2px 细线，指针进右侧条带才展开成 8px 并露出上下箭头。
    bool barHot = false;
    bool barDrag = false;
    float barGrab = 0.f;
    int barBtn = -1;            // 按下的箭头：-1 无，0 上，1 下
    TitleBar* titleBar = nullptr;
    HWND hwnd = nullptr;        // 主窗口（标题栏按钮要 PostMessage 用它）
    bool skipPresent = false;   // 基准测试用：跳过垂直同步，只量 CPU 与提交耗时
    Button* probeBtn = nullptr; // 第 3 页的"次按钮"，给截图模式挂悬停/按下态用
    Button* probePrimary = nullptr;   // 同一行的"主按钮"，用来看强调色按下有多深
    // 材质句柄
    uint32_t matMica = Renderer::kNoMaterial;
    uint32_t matAcrylic = Renderer::kNoMaterial;
    uint32_t matAcrylicPlain = Renderer::kNoMaterial;
    Control* popAnchor = nullptr;   // 第 5 页"快捷设置"按钮，截图模式用来摊开 Popover

    // 外观设置（第 9 页）
    bool dark = false;
    bool themeDark = false;   // 主题当前真正铺的是哪一套，避免每次 Build 都重铺
    int backdropKind = 0;     // 0 = Mica，1 = Mica Alt，2 = 关闭（纯色）
    bool acrylicOn = true;
    Control* probeSwitch = nullptr;
};

Gallery g;
IconSet g_icons;
bool g_hasIcons = false;

const Color kBg = Color::Hex(0xFFF3F3F3);          // 浅色兜底，实际取 surface.base
const Color kSection = Color::Hex(0xFF6B6B6B);     // 仅演示页脚的说明文字

void SetTip(Control* c, const wchar_t* text) {
    if (!c) return;
    g.tips.push_back({ c, text });
}

const std::wstring* TipOf(Control* c) {
    for (auto& kv : g.tips) if (kv.first == c) return &kv.second;
    return nullptr;
}

// 收提示统一走这里：等待计时必须一起清零，否则关掉的下一秒又满足 700ms 条件，
// 提示会立刻自己冒回来（点一下按钮、提示又弹出来就是这么来的）。
void HideTip() {
    if (g.tip && g.tip->IsOpen()) g.tip->Close();
    g.tipWait = 0.f;
}

template <typename T>
T* Add(T* c) {
    g.owned.emplace_back(c);
    c->AttachTheme(&g.theme);
    g.all.push_back(c);
    return c;
}

Text* Section(const wchar_t* title) {    auto* t = Add(new Text());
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

// 正文小工具：定义在下面的匿名命名空间里，先声明给更早的页面构建函数用
namespace {
Text* VText(float size, int weight, bool secondary, bool wrap);
StackPanel* VRow(float gap);
}  // namespace

// ---------------------------------------------------------------- 外观

// 主题色 + 材质句柄：Build 每次都要走一遍（页面重建后控件要拿新句柄），
// 设置页改完也走这里，然后靠 needRebuild 让主循环整页重建。
void ApplyThemeColors() {
    if (g.themeDark == g.dark) return;
    g.themeDark = g.dark;
    if (g.dark) ApplyFluent2Dark(g.theme);
    else ApplyFluent2(g.theme);
    // xml 的 <dark> 块跟着一起切，否则 xml 里钉死的浅色值会压在深色预设上
    g.theme.SetDark(g.dark);
}

void RegisterMaterials() {
    const bool hasBackdrop = g.backdropKind != 2;
    g.matMica = !hasBackdrop ? Renderer::kNoMaterial
                             : g.r.AddMaterial(g.backdropKind == 1 ? MicaAltSpec(g.dark) : MicaSpec(g.dark));
    // 句柄总是注册：关掉 Acrylic 只是不挂到控件，规格留在表里，
    // 免得反复开关堆一串句柄。
    g.matAcrylic = g.r.AddMaterial(AcrylicSpec(g.dark));
    g.matAcrylicPlain = g.r.AddMaterial(AcrylicPlainSpec(g.dark));
    if (!g.acrylicOn) g.matAcrylic = Renderer::kNoMaterial;
    g.r.SetBackdrop(g.matMica);
    g.r.InvalidateMaterials();
}

// ---------------------------------------------------------------- 图标网格
//
// 一万多个图标不可能一次全铺：控件的 Measure/Arrange 是按个走的，铺满就是
// 十几万次布局。所以这里一页只排 cols×12 个，翻页由外部按钮驱动，
// 每格的名字 layout 与字形 handle 都缓存，滚动和重绘都不再重新量字。

std::wstring ShortIconName(const std::wstring& full) {
    std::wstring s = full;
    const std::wstring pre = L"ic_fluent_";
    if (s.rfind(pre, 0) == 0) s = s.substr(pre.size());
    const std::wstring sfx = L"_24_regular";
    if (s.size() > sfx.size() && s.compare(s.size() - sfx.size(), sfx.size(), sfx) == 0)
        s = s.substr(0, s.size() - sfx.size());
    for (wchar_t& c : s) if (c == L'_') c = L' ';
    return s;
}

class IconGrid : public Control {
public:
    IconGrid() : Control("icongrid") { A11y().role = "grid"; }

    void SetAll(std::vector<std::wstring> names) {
        all_ = std::move(names);
        short_.clear();
        short_.reserve(all_.size());
        for (const auto& n : all_) short_.push_back(ShortIconName(n));
        view_.clear();
        view_.reserve(all_.size());
        for (size_t i = 0; i < all_.size(); ++i) view_.push_back((int)i);
        text_.assign(all_.size(), 0u);
        page_ = 0;
        Invalidate();
    }

    void SetFilter(const std::wstring& q) {
        filter_ = q;
        for (wchar_t& c : filter_) c = (wchar_t)towlower(c);
        view_.clear();
        if (filter_.empty()) {
            for (size_t i = 0; i < all_.size(); ++i) view_.push_back((int)i);
        } else {
            for (size_t i = 0; i < all_.size(); ++i) {
                std::wstring low = short_[i];
                for (wchar_t& c : low) c = (wchar_t)towlower(c);
                if (low.find(filter_) != std::wstring::npos) view_.push_back((int)i);
            }
        }
        page_ = 0;
        if (onStatus_) Report();
        Invalidate();
    }

    void SetOnStatus(std::function<void(const std::wstring&)> cb) { onStatus_ = std::move(cb); }
    void SetOnPick(std::function<void(const std::wstring&)> cb) { onPick_ = std::move(cb); }
    const std::wstring& Picked() const { return picked_; }

    // 供外部翻页按钮用
    int PageCount() const {
        const int per = PerPage();
        return (std::max)(1, ((int)view_.size() + per - 1) / per);
    }
    int Page() const { return page_; }
    void SetPage(int p) {
        p = (int)Clampf((float)p, 0.f, (float)(PageCount() - 1));
        if (p == page_) return;
        page_ = p;
        hover_ = -1;
        if (onStatus_) Report();
        Invalidate();
    }

    void Report() const {
        if (!onStatus_) return;
        wchar_t buf[128];
        swprintf_s(buf, L"%d 个图标 · 第 %d / %d 页%s",
                   (int)view_.size(), page_ + 1, PageCount(),
                   picked_.empty() ? L"" : L" · 已复制");
        onStatus_(buf);
    }

    Size Measure(const Size& available, Renderer*) override {
        cols_ = (std::max)(1, (int)(available.w / kMinColW));
        cellW_ = available.w / (float)cols_;
        return Size{ available.w, kRows * kRowH };
    }

    void Paint(Renderer& r, DrawList& dl, const StyleSnapshot& style) override {
        if (rect_.Empty() || view_.empty()) return;
        cols_ = (std::max)(1, (int)(rect_.w / kMinColW));
        cellW_ = rect_.w / (float)cols_;

        TextSpec glyph;
        glyph.family = r.FamilyOfFile(style.TextOf("icon.file.regular", L"icons.ttf"));
        glyph.size = 22.f;
        glyph.align = 1;

        TextSpec label;
        label.family = L"Segoe UI";
        label.size = 10.f;
        label.align = 1;
        label.ellipsis = true;

        // 页面底色就是 #F3F3F3，hover 千万不能用 #F2F2F2 这种同族灰，撞色等于没反馈：
        // 这里走"浮起来"的路子——白底，选中再加一圈主色描边。
        const Color hoverBg = Color::White();
        const Color accent = style.ColorOf("accent", Color::Hex(0xFF0F6CBD));
        const Color nameFg = style.ColorOf("secondary", Color::Hex(0xFF5C5C5C));
        const Color iconFg = style.ColorOf("icon.color", Color::Hex(0xFF1B1B1B));

        const int per = PerPage();
        const int base = page_ * per;
        const int end = (std::min)((int)view_.size(), base + per);

        for (int i = base; i < end; ++i) {
            const int slot = i - base;
            const int cx = slot % cols_, cy = slot / cols_;
            const Rect cell(rect_.x + cx * cellW_, rect_.y + cy * kRowH, cellW_, kRowH);
            const int idx = view_[i];

            if (idx == pickedIdx_ || idx == hover_) {
                const Rect box(cell.x + 3.f, cell.y + 3.f, cell.w - 6.f, cell.h - 6.f);
                dl.FillRound(box, 4.f, hoverBg);
                if (idx == pickedIdx_) dl.StrokeRound(box, 4.f, 1.5f, accent);
            }

            uint32_t cp = 0;
            if (!g_icons.Glyph(all_[idx], &cp)) continue;
            const std::wstring meta(1, (wchar_t)cp);
            uint32_t h = text_[idx];
            if (h == 0) {
                h = r.AddText(meta, glyph, 24.f);
                // 名字和字形同批建，key 里带名字，换个图标就是另一条记录
                text_[idx] = h;
            }
            Rect gb = r.TextBounds(h);
            dl.Text(h, Rect(cell.x + (cellW_ - 24.f) * 0.5f, cell.y + 10.f, 24.f, gb.h), iconFg);
            uint32_t th = r.AddText(short_[idx], label, cellW_ - 12.f);
            Rect tb = r.TextBounds(th);
            dl.Text(th, Rect(cell.x + 6.f, cell.y + 42.f, cellW_ - 12.f, tb.h), nameFg);
        }
    }

    void OnPointerMove(const Point& p) override {
        int idx = IndexAt(p);
        if (idx != hover_) { hover_ = idx; Invalidate(); }
    }
    // 网格自己处理命中和 hover，必须声明为可交互，否则 demo 的 HitAt 直接把它跳过
    bool Interactive() const override { return true; }
    int CursorKind() const override { return 1; }

    // 给截图模式用：按格子序号触发一次"点击复制"
    void ClickSlot(int slot) {
        if (slot < 0 || slot >= PerPage()) return;
        const int cx = slot % cols_, cy = slot / cols_;
        OnPointerDown(Point(rect_.x + (cx + 0.5f) * cellW_, rect_.y + (cy + 0.5f) * kRowH));
    }
    void OnPointerDown(const Point& p) override {
        pickedIdx_ = IndexAt(p);
        if (pickedIdx_ >= 0) {
            picked_ = all_[pickedIdx_];
            if (onPick_) onPick_(picked_);
            if (onStatus_) Report();
            Invalidate();
        }
    }
    void OnPointerUp(const Point&) override {}

private:
    int PerPage() const { return (std::max)(1, cols_) * kRows; }

    int IndexAt(const Point& p) const {
        if (rect_.Empty() || view_.empty()) return -1;
        const int cx = (int)((p.x - rect_.x) / cellW_);
        const int cy = (int)((p.y - rect_.y) / kRowH);
        if (cx < 0 || cx >= cols_ || cy < 0 || cy >= kRows) return -1;
        const int slot = page_ * PerPage() + cy * cols_ + cx;
        if (slot < 0 || slot >= (int)view_.size()) return -1;
        return view_[slot];
    }

    static constexpr float kMinColW = 132.f;
    static constexpr float kRowH = 68.f;
    static constexpr int kRows = 7;

    std::vector<std::wstring> all_;
    std::vector<std::wstring> short_;
    std::vector<int> view_;          // 过滤后的下标
    std::vector<uint32_t> text_;     // 每格字形 layout，0 = 未建
    std::wstring filter_;
    std::wstring picked_;
    std::function<void(const std::wstring&)> onStatus_;
    std::function<void(const std::wstring&)> onPick_;
    int cols_ = 4;
    float cellW_ = 148.f;
    int page_ = 0;
    int hover_ = -1;
    int pickedIdx_ = -1;
    float glyphW_ = 0.f;
};

IconGrid* g_iconGrid = nullptr;


void BuildFoundation() {
    float L = g.contentX, W = g.contentW, y = 108.f;

    // ---- Text：Fluent 2 字号阶梯，右侧标规格 ----
    {
        auto* s1 = Section(L"Text · 字号阶梯（Type Ramp）");
        Layout(s1, L, y, W); y += 20.f;

        struct Ramp { TypeRole role; const wchar_t* sample; const wchar_t* spec; };
        const Ramp ramps[] = {
            { TypeRole::Caption1, L"Caption 说明文字，用于辅助信息与标签。", L"12 / 400" },
            { TypeRole::Body1, L"Body 正文，The quick brown fox 跳到懒狗身上。", L"14 / 400" },
            { TypeRole::Subtitle1, L"Subtitle 小标题", L"20 / 600" },
            { TypeRole::Title2, L"Title 标题", L"28 / 600" },
        };
        for (const Ramp& r : ramps) {
            auto* t = Add(new Text());
            t->SetRole(r.role);
            t->SetText(r.sample);
            float h = Layout(t, L, y, W - 96.f);

            auto* spec = Add(new Text());
            spec->SetRole(TypeRole::Caption1);
            spec->SetSecondary(true);
            spec->SetText(r.spec);
            spec->SetAlign(2);
            Layout(spec, L + W - 88.f, y + 3.f, 88.f, 16.f);
            y += h;
        }

        // TextBlock 的 TextTrimming：宽度不够时按字符用 … 收尾，不是把字切掉
        {
            const wchar_t* kLong =
                L"这一行刻意写得很长，用来验证 TextTrimming=CharacterEllipsis："
                L"宽度不够时应当在最后一个放得下的字符后面补省略号，而不是硬裁半截字。";
            auto* trim = Add(new Text());
            trim->SetText(kLong);
            trim->SetEllipsis(true);
            trim->Arrange(Rect(L, y + 4.f, 340.f, 20.f));

            auto* note = Add(new Text());
            note->SetRole(TypeRole::Caption1);
            note->SetSecondary(true);
            note->SetText(L"Ellipsis · 340 宽");
            note->SetAlign(2);
            Layout(note, L + 348.f, y + 6.f, W - 348.f, 16.f);
            y += 28.f;
        }
        y += 4.f;
    }

    // ---- Icon ----
    {
        y += 8.f;
        auto* s2 = Section(L"Icon · 官方图标，Regular / Filled 两套 + 四档尺寸");
        Layout(s2, L, y, W); y += 22.f;

        const wchar_t* iconNames[] = {
            L"add_24_regular", L"dismiss_24_regular", L"search_24_regular",
            L"settings_24_regular", L"star_24_regular", L"delete_24_regular",
            L"heart_24_regular", L"share_24_regular",
        };
        for (bool filled : { false, true }) {
            float ix = L;
            for (const wchar_t* name : iconNames) {
                // filled 表里的名字是 *_filled；直接拿 *_regular 去查会命中 Regular 码位，
                // 再用 Filled 字体画出来就是另一个图标——之前那排乱掉的图标就是这么来的。
                std::wstring key(name);
                if (filled) {
                    size_t at = key.rfind(L"_regular");
                    if (at != std::wstring::npos) key = key.substr(0, at) + L"_filled";
                }
                uint32_t cp = 0;
                if (!g_icons.Glyph(key, &cp, filled) && !g_icons.Glyph(name, &cp, false)) continue;
                auto* ic = Add(new Icon());
                ic->SetGlyph(cp);
                ic->SetSize(20.f);
                ic->SetFilled(filled);
                ic->Arrange(Rect(ix, y, 20.f, 20.f));
                ix += 20.f + 18.f;
            }
            y += 22.f;
        }

        {
            float ix = L;
            for (float px : { 16.f, 20.f, 24.f, 32.f }) {
                uint32_t cp = 0;
                if (!g_icons.Glyph(L"star_24_regular", &cp)) continue;
                auto* ic = Add(new Icon());
                ic->SetGlyph(cp);
                ic->SetSize(px);
                ic->Arrange(Rect(ix, y + (32.f - px), px, px));
                ix += 32.f + 28.f;      // 固定步长，不同尺寸才排得齐
            }
            y += 28.f;
        }
    }

    // ---- Badge ----
    {
        y += 8.f;
        auto* s3 = Section(L"Badge · 圆点 / 数字 / 文本");
        Layout(s3, L, y, W); y += 22.f;

        const float rowH = 20.f;
        float x = L;
        auto* b0 = Add(new Badge());
        b0->Arrange(Rect(x, y + 2.f, 8.f, 8.f));
        x += 8.f + 14.f;

        for (const wchar_t* c : { L"3", L"99+", L"New" }) {
            auto* b = Add(new Badge());
            b->SetContent(c);
            Size want = b->Measure(Size{ 80.f, 40.f }, &g.r);
            b->Arrange(Rect(x, y + (rowH - want.h) * 0.5f, want.w, want.h));
            x += want.w + 12.f;
        }
        y += rowH + 8.f;
    }

    // ---- Tag ----
    {
        y += 8.f;
        auto* s4 = Section(L"Tag · 常态 / 可关闭 / 选中 / 禁用");
        Layout(s4, L, y, W); y += 22.f;

        float x = L;
        const wchar_t* labels[] = { L"设计", L"可关闭", L"已选中", L"禁用" };
        for (int i = 0; i < 4; ++i) {
            auto* tag = Add(new Tag());
            tag->SetText(labels[i]);
            if (i == 1) tag->SetDismissible(true);
            if (i == 2) tag->SetStateBit(ControlState::Selected, true);
            if (i == 3) tag->SetStateBit(ControlState::Disabled, true);
            Size want = tag->Measure(Size{ 200.f, 40.f }, &g.r);
            tag->Arrange(Rect(x, y, want.w, want.h));
            x += want.w + 10.f;
        }
        y += 24.f + 8.f;
    }

    // ---- Divider ----
    {
        y += 8.f;
        auto* s5 = Section(L"Divider · 横线分组，竖线切分同一行内容");
        Layout(s5, L, y, W); y += 22.f;

        auto* d1 = Add(new Divider());
        d1->Arrange(Rect(L, y, W, 1.f));
        y += 10.f;

        auto* d2 = Add(new Divider());
        d2->SetOrientation(Orientation::Vertical);
        d2->Arrange(Rect(L + 168.f, y, 1.f, 20.f));
        auto* dtext = Add(new Text());
        dtext->SetText(L"竖分割线右侧的说明文字");
        dtext->SetSecondary(true);
        Layout(dtext, L + 184.f, y - 1.f, 360.f, 22.f);
        y += 20.f + 8.f;
    }

    // ---- Avatar ----
    {
        y += 8.f;
        auto* s6 = Section(L"PersonPicture · 40 / 32 / 24 三档，圆形与方形；位图 / 缩写 / 图标三路源，右下角在线状态点");
        Layout(s6, L, y, W); y += 22.f;

        float x = L;
        // 位图头像排第一个：和后面的缩写头像对比着看，能看出是"图"不是"字"
        {
            auto* av = Add(new Avatar());
            av->SetSource(L"assets\\avatar.png");
            av->SetSize(40.f);
            av->SetPresence(Avatar::Presence::Online);
            av->Arrange(Rect(x, y, 40.f, 40.f));
            x += 52.f;
            auto* av2 = Add(new Avatar());
            av2->SetSource(L"assets\\avatar.png");
            av2->SetSize(32.f);
            av2->SetCircle(false);
            av2->Arrange(Rect(x, y + 8.f, 32.f, 32.f));
            x += 44.f;
        }
        struct Av { const wchar_t* txt; float size; bool circle; uint32_t color; Avatar::Presence pr; };
        const Av avs[] = {
            { L"XG", 40.f, true, 0, Avatar::Presence::Online },
            { L"CY", 32.f, true, 0, Avatar::Presence::Away },
            { L"UI", 32.f, false, 0, Avatar::Presence::None },
            { L"PR", 24.f, true, 0xFF7A3E9D, Avatar::Presence::Busy },
        };
        for (const Av& a : avs) {
            auto* av = Add(new Avatar());
            av->SetInitials(a.txt);
            av->SetCircle(a.circle);
            av->SetPresence(a.pr);
            if (a.color) av->SetColor(Color::Hex(a.color));
            av->Arrange(Rect(x, y + (40.f - a.size), a.size, a.size));
            x += a.size + 12.f;
        }
        // 没人像：用 person 图标占位
        {
            auto* av = Add(new Avatar());
            av->SetSize(40.f);
            av->SetIcon(62910);   // person_24_regular
            av->SetColor(Color::Hex(0xFF6B6B6B));
            av->Arrange(Rect(x, y, 40.f, 40.f));
            x += 40.f + 12.f;
            auto* av2 = Add(new Avatar());
            av2->SetSize(40.f);
            av2->SetIcon(62910);
            av2->SetPresence(Avatar::Presence::Offline);
            av2->SetColor(Color::Hex(0xFF4B6E8C));
            av2->Arrange(Rect(x, y, 40.f, 40.f));
        }
        y += 38.f;
    }

    // ---- Skeleton ----
    {
        y += 8.f;
        auto* s7 = Section(L"Skeleton · 呼吸态，宽度按行内容给");
        Layout(s7, L, y, W); y += 22.f;

        const float widths[] = { 0.62f, 0.46f, 0.31f };
        for (float k : widths) {
            auto* sk = Add(new Skeleton());
            sk->SetHeight(12.f);
            sk->Arrange(Rect(L, y, W * k, 12.f));
            y += 10.f + 5.f;
        }
        y += 4.f;
    }

    // ---- Spinner ----
    {
        y += 8.f;
        auto* s8 = Section(L"Spinner · 16 / 24 / 32 三档");
        Layout(s8, L, y, W); y += 22.f;

        float x = L;
        for (float px : { 16.f, 24.f, 32.f }) {
            auto* sp = Add(new Spinner());
            sp->SetSize(px);
            sp->Arrange(Rect(x, y, px, px));
            x += px + 24.f;
        }
        y += 30.f + 16.f;
    }

    // ---- ProgressRing / ProgressBar ----
    {
        auto* s9 = Section(L"ProgressRing · 不确定态弧长呼吸 + 旋转；确定态吃 Value");
        Layout(s9, L, y, W); y += 22.f;

        float x = L;
        for (float px : { 20.f, 32.f, 48.f }) {
            auto* ring = Add(new ProgressRing());
            ring->SetSize(px);
            ring->Arrange(Rect(x, y, px, px));
            x += px + 28.f;
        }
        {
            auto* d1 = Add(new ProgressRing());
            d1->SetSize(32.f);
            d1->SetValue(0.25f);
            d1->Arrange(Rect(x, y, 32.f, 32.f));
            x += 32.f + 20.f;
            auto* d2 = Add(new ProgressRing());
            d2->SetSize(32.f);
            d2->SetValue(0.65f);
            d2->Arrange(Rect(x, y, 32.f, 32.f));
            x += 32.f + 20.f;
            auto* d3 = Add(new ProgressRing());
            d3->SetSize(32.f);
            d3->SetValue(1.f);
            d3->Arrange(Rect(x, y, 32.f, 32.f));
        }
        y += 48.f + 18.f;

        auto* s10 = Section(L"ProgressBar · 确定 / 不确定 / 暂停 / 错误 四态");
        Layout(s10, L, y, W); y += 22.f;

        const struct { const wchar_t* label; ProgressBar::BarState st; float v; } kBars[] = {
            { L"确定 42%", ProgressBar::BarState::Normal, 0.42f },
            { L"不确定", ProgressBar::BarState::Indeterminate, 0.f },
            { L"暂停", ProgressBar::BarState::Paused, 0.6f },
            { L"错误", ProgressBar::BarState::Error, 0.6f },
        };
        for (const auto& it : kBars) {
            auto* bar = Add(new ProgressBar());
            bar->SetState(it.st);
            bar->SetValue(it.v);
            Size want = bar->Measure(Size{ 420.f, 40.f }, &g.r);
            bar->Arrange(Rect(L, y + 4.f, want.w, want.h));

            auto* lb = Add(new Text());
            lb->SetRole(TypeRole::Caption1);
            lb->SetSecondary(true);
            lb->SetText(it.label);
            Layout(lb, L + 436.f, y, 120.f, 16.f);
            y += 26.f;
        }
        y += 6.f;
    }

    // ---- Border ----
    {
        auto* s11 = Section(L"Border · 背景 / 描边 / 圆角 / 内边距；ContentRect 给宿主算内层位置");
        Layout(s11, L, y, W); y += 22.f;

        struct BDef { const wchar_t* note; float radius; float thick; uint32_t bg; uint32_t bd; };
        const BDef kB[] = {
            { L"圆角 4 · 白底 1px 描边（卡片）", 4.f, 1.f, 0xFFFFFFFF, 0xFFE0E0E0 },
            { L"圆角 6 · 品牌浅底 无描边", 6.f, 0.f, 0xFFEFF4FF, 0x00000000 },
            { L"圆角 2 · 亚克力灰 1px 描边（小控件壳）", 2.f, 1.f, 0xCCEDEDED, 0x33000000 },
        };
        float x = L;
        for (const auto& d : kB) {
            auto* bd = Add(new Border());
            bd->SetBackground(Color::Hex(d.bg));
            bd->SetStroke(Color::Hex(d.bd));
            bd->SetStrokeThickness(d.thick);
            bd->SetRadius(d.radius);
            bd->Arrange(Rect(x, y, 150.f, 72.f));

            auto* note = Add(new Text());
            note->SetRole(TypeRole::Caption1);
            note->SetSecondary(true);
            note->SetText(d.note);
            note->SetWrap(true);
            Layout(note, x, y + 78.f, 150.f);
            x += 166.f;
        }
        y += 78.f + 44.f;
    }

    // ---- Image ----
    {
        auto* s12 = Section(L"Image · WIC 解码；Uniform 留白 / UniformToFill 裁切 / 无图占位");
        Layout(s12, L, y, W); y += 22.f;

        const wchar_t* kShot = L"assets\\avatar.png";
        struct IDef { const wchar_t* note; Image::Stretch st; };
        const IDef kI[] = {
            { L"Uniform", Image::Stretch::Uniform },
            { L"UniformToFill · 圆角 6 蒙版", Image::Stretch::UniformToFill },
            { L"无源 → 占位", Image::Stretch::Uniform },
        };
        float x = L;
        for (int i = 0; i < 3; ++i) {
            auto* img = Add(new Image());
            img->SetRadius(6.f);
            img->SetStretch(kI[i].st);
            if (i < 2) img->SetSource(kShot);
            else img->SetSource(L"Z:\\nope\\not_here.png");
            img->Arrange(Rect(x, y, 200.f, 132.f));

            auto* note = Add(new Text());
            note->SetRole(TypeRole::Caption1);
            note->SetSecondary(true);
            note->SetText(kI[i].note);
            Layout(note, x, y + 138.f, 200.f);
            x += 216.f;
        }
        y += 138.f + 28.f;
    }
}

void BuildInput() {
    float L = g.contentX, W = g.contentW, y = 108.f;

    // ---- Button ----
    auto* s1 = Section(L"Button · primary / secondary / subtle / transparent + 图标 + 禁用");
    Layout(s1, L, y, W); y += 24.f;

    float x = L;
    struct BtnSpec { const char* variant; const wchar_t* label; bool icon; bool disabled; };
    for (const BtnSpec& b : { BtnSpec{ "primary", L"Primary", false, false },
                              BtnSpec{ "secondary", L"Secondary", false, false },
                              BtnSpec{ "subtle", L"Subtle", false, false },
                              BtnSpec{ "transparent", L"Transparent", false, false },
                              BtnSpec{ "primary", L"保存", true, false },
                              BtnSpec{ "secondary", L"禁用", false, true } }) {
        auto* btn = Add(new Button());
        btn->SetVariant(b.variant);
        btn->SetText(b.label);
        if (b.icon) {
            uint32_t cp = 0;
            if (g_icons.Glyph(L"checkmark_24_regular", &cp)) btn->SetGlyph(cp);
        }
        if (b.disabled) btn->SetStateBit(ControlState::Disabled, true);
        Size want = btn->Measure(Size{ 300.f, 60.f }, &g.r);
        btn->Arrange(Rect(x, y, want.w, 32.f));
        x += want.w + 10.f;
    }
    y += 32.f + 14.f;

    // ---- Link ----
    auto* s2 = Section(L"HyperlinkButton · 常态 / 已访问 / 带图标 / 禁用，悬停出现下划线");
    Layout(s2, L, y, W); y += 24.f;
    {
        float lx = L;
        auto* link = Add(new Link());
        link->SetText(L"查看完整文档");
        Size w1 = link->Measure(Size{ 240.f, 40.f }, &g.r);
        link->Arrange(Rect(lx, y, w1.w, w1.h));
        lx += w1.w + 24.f;

        auto* linkV = Add(new Link());
        linkV->SetText(L"已经访问过");
        linkV->SetVisited(true);
        Size wv = linkV->Measure(Size{ 240.f, 40.f }, &g.r);
        linkV->Arrange(Rect(lx, y, wv.w, wv.h));
        lx += wv.w + 24.f;

        auto* linkI = Add(new Link());
        linkI->SetText(L"打开 GitHub");
        linkI->SetGlyph(63152);   // share_24_regular
        Size wi = linkI->Measure(Size{ 240.f, 40.f }, &g.r);
        linkI->Arrange(Rect(lx, y, wi.w, wi.h));
        lx += wi.w + 24.f;

        auto* link2 = Add(new Link());
        link2->SetText(L"这个不可点");
        link2->SetStateBit(ControlState::Disabled, true);
        Size w2 = link2->Measure(Size{ 240.f, 40.f }, &g.r);
        link2->Arrange(Rect(lx, y, w2.w, w2.h));
    }
    y += 22.f + 14.f;

    // ---- Checkbox ----
    auto* s3 = Section(L"Checkbox · 未选 / 已选 / 半选 / 禁用");
    Layout(s3, L, y, W); y += 24.f;
    x = L;
    for (int i = 0; i < 4; ++i) {
        auto* cb = Add(new Checkbox());
        cb->SetLabel(i == 0 ? L"同意条款" : (i == 1 ? L"已选中" : (i == 2 ? L"半选" : L"禁用")));
        if (i == 1) cb->SetChecked(true);
        if (i == 2) cb->SetIndeterminate(true);
        if (i == 3) cb->SetStateBit(ControlState::Disabled, true);
        Size want = cb->Measure(Size{ 200.f, 40.f }, &g.r);
        cb->Arrange(Rect(x, y, want.w, 20.f));
        x += want.w + 28.f;
    }
    y += 20.f + 14.f;

    // ---- Radio ----
    auto* s4 = Section(L"Radio · 同组互斥，点击已选不取消");
    Layout(s4, L, y, W); y += 24.f;
    x = L;
    Radio* radios[3] = {};
    for (int i = 0; i < 3; ++i) {
        auto* rd = Add(new Radio());
        rd->SetLabel(i == 0 ? L"按周" : (i == 1 ? L"按月" : L"按年"));
        if (i == 1) rd->SetChecked(true);
        Size want = rd->Measure(Size{ 160.f, 40.f }, &g.r);
        rd->Arrange(Rect(x, y, want.w, 20.f));
        x += want.w + 24.f;
        radios[i] = rd;
    }
    for (auto* r1 : radios) {
        r1->SetOnSelect([r1, radios]() {
            for (auto* r2 : radios) if (r2 != r1) r2->SetChecked(false);
        });
    }
    {
        auto* rd = Add(new Radio());
        rd->SetLabel(L"禁用");
        rd->SetChecked(true);
        rd->SetStateBit(ControlState::Disabled, true);
        Size want = rd->Measure(Size{ 160.f, 40.f }, &g.r);
        rd->Arrange(Rect(x, y, want.w, 20.f));
    }
    y += 20.f + 14.f;

    // ---- Switch ----
    auto* s5 = Section(L"Switch · 关 / 开 / 禁用，滑块减速过渡");
    Layout(s5, L, y, W); y += 24.f;
    x = L;
    for (int i = 0; i < 3; ++i) {
        auto* sw = Add(new Switch());
        if (i == 1) sw->SetOn(true);
        if (i == 2) sw->SetStateBit(ControlState::Disabled, true);
        Size want = sw->Measure(Size{ 80.f, 40.f }, &g.r);
        sw->Arrange(Rect(x, y, want.w, 20.f));
        x += want.w + 24.f;
    }
    y += 20.f + 14.f;

    // ---- Slider ----
    auto* s6 = Section(L"Slider · 点击定位 / 拖动 / Shift + 方向键");
    Layout(s6, L, y, W); y += 24.f;
    {
        auto* sl = Add(new Slider());
        sl->SetRange(0.f, 100.f);
        sl->SetValue(0.35f);
        sl->Arrange(Rect(L, y, 420.f, 32.f));

        auto* val = Add(new Text());
        val->SetSecondary(true);
        val->Arrange(Rect(L + 440.f, y + 6.f, 48.f, 20.f));
        auto showVal = [val](float v01) {
            wchar_t buf[32];
            swprintf_s(buf, L"%d", (int)(v01 * 100.f + 0.5f));
            val->SetText(buf);
            val->Invalidate();
        };
        showVal(sl->Value());
        sl->SetOnChange([showVal](float v01) { showVal(v01); });
    }
    y += 32.f + 12.f;

    // ---- Input ----
    auto* s8 = Section(L"Input · 占位 / 已有文本 / 禁用；支持选区、Ctrl+A·C·X·V、双击选词、IME 组字");
    Layout(s8, L, y, W); y += 24.f;
    {
        auto* in0 = Add(new Input());
        in0->SetPlaceholder(L"点这里，然后随便打点字…");
        in0->Arrange(Rect(L, y, 480.f, 32.f));
        y += 32.f + 10.f;

        auto* in1 = Add(new Input());
        in1->SetText(L"中文 AB 你好，光标可以移动");
        in1->Arrange(Rect(L, y, 480.f, 32.f));
        y += 32.f + 10.f;

        auto* in2 = Add(new Input());
        in2->SetPlaceholder(L"这个禁用");
        in2->SetStateBit(ControlState::Disabled, true);
        in2->Arrange(Rect(L, y, 480.f, 32.f));
        y += 32.f;
    }
}

namespace {
// 行内占位：StackPanel 只有统一 gap，分隔线两侧要不同间距时用它填一格
class Spacer : public Control {
public:
    Spacer() : Control("spacer") { A11y().role = "none"; }
    Size Measure(const Size&, Renderer*) override { return Size{}; }
    void Paint(Renderer&, DrawList&, const StyleSnapshot&) override {}
};
} // namespace

// 第二页（新模型）：整页就是一个虚拟列表。
// 8 个 section 描述完就完了，视口外的那几段连控件都不存在，
// 滚动时靠 VirtualStack 的池来回倒手。
void BuildButtonsSections() {
    const float L = g.contentX, W = g.contentW;

    uint32_t chevron = 0, check = 0, undo = 0, redo = 0, gear = 0, sort = 0, filter = 0, download = 0;
    if (g_hasIcons) {
        g_icons.Glyph(L"chevron_down_24_regular", &chevron);
        if (!g_icons.Glyph(L"checkmark_24_regular", &check)) check = 62101;
        g_icons.Glyph(L"arrow_undo_24_regular", &undo);
        g_icons.Glyph(L"arrow_redo_24_regular", &redo);
        g_icons.Glyph(L"settings_24_regular", &gear);
        g_icons.Glyph(L"arrow_sort_24_regular", &sort);
        g_icons.Glyph(L"filter_24_regular", &filter);
        g_icons.Glyph(L"arrow_download_24_regular", &download);
    }

    // 下拉菜单整页共用一份：同一时刻只可能开一个，跟着 Gallery 活过 Build
    g.popMenu = std::make_unique<Menu>();
    g.popMenu->AttachTheme(&g.theme);
    g.popMenu->SetCheckGlyph(check);
    g.popMenu->AddItem(L"按名称排序", sort);
    g.popMenu->AddItem(L"按修改时间排序");
    g.popMenu->AddToggle(L"包含子文件夹", true, 0);
    g.popMenu->AddSeparator();
    g.popMenu->AddItem(L"导出为 CSV…", download);
    g.popMenu->SetMinWidth(200.f);
    g.popMenu->SetOnPick([](size_t i) { OutputDebugStringW((L"menu " + std::to_wstring(i) + L"\n").c_str()); });

    auto openMenu = [](Control* anchor) {
        const bool wasOpen = g.popMenu->IsOpen();
        if (wasOpen) {
            g.popMenu->Close();
        } else {
            g.popMenu->SetAnchor(anchor->ScreenBounds());
            g.popMenu->Open();
        }
        auto syncArrow = [](Control* c, bool on) {
            if (auto* d = dynamic_cast<DropDownButton*>(c)) d->SetExpanded(on);
            else if (auto* s = dynamic_cast<SplitButton*>(c)) s->SetExpanded(on);
        };
        syncArrow(anchor, !wasOpen);
        g.popMenu->SetOnClosed([anchor] {
            if (auto* d = dynamic_cast<DropDownButton*>(anchor)) d->SetExpanded(false);
            else if (auto* s = dynamic_cast<SplitButton*>(anchor)) s->SetExpanded(false);
            g.pendingPage = -1;
            // 段可能已经被回收，别去碰 anchor 的边界，整窗重绘一次最省事
            g.dirtyAcc = g.dirtyAcc.Union(g.client);
        });
    };

    auto row = [](float gap) {
        auto* r = new StackPanel();
        r->SetOrientation(StackPanel::Orientation::Horizontal);
        r->SetGap(gap);
        return r;
    };
    auto column = [](float gap) {
        auto* c = new StackPanel();
        c->SetOrientation(StackPanel::Orientation::Vertical);
        c->SetGap(gap);
        return c;
    };
    // 分隔线两边的空档：StackPanel 只有统一 gap，这里塞一个固定宽的占位
    auto spacer = [](StackPanel* into, float w) {
        auto* s = new Spacer();
        into->AddChild(s);
        into->SetChildFixedMain(s, w);
    };

    std::vector<SectionPage::Entry> secs;

    // ---- ToggleButton ----
    secs.push_back({ L"ToggleButton · 点击切换 on/off，选中走浅主色底 + 主色描边", L"", 104.f,
                     [row, column, check, gear] {
                         auto* c = column(10.f);
                         auto* r1 = row(12.f);
                         auto* tb = new ToggleButton();
                         tb->SetText(L"切换");
                         r1->AddChild(tb);
                         auto* tbOn = new ToggleButton();
                         tbOn->SetText(L"已选中");
                         tbOn->SetToggled(true);
                         r1->AddChild(tbOn);
                         auto* tbDis = new ToggleButton();
                         tbDis->SetText(L"禁用");
                         tbDis->SetStateBit(ControlState::Disabled, true);
                         r1->AddChild(tbDis);
                         auto* tbDisOn = new ToggleButton();
                         tbDisOn->SetText(L"禁用已选");
                         tbDisOn->SetToggled(true);
                         tbDisOn->SetStateBit(ControlState::Disabled, true);
                         r1->AddChild(tbDisOn);
                         c->AddChild(r1);

                         auto* r2 = row(12.f);
                         auto* tbIcon = new ToggleButton();
                         tbIcon->SetGlyph(check);
                         tbIcon->SetText(L"同步");
                         tbIcon->SetToggled(true);
                         r2->AddChild(tbIcon);
                         auto* tbSquare = new ToggleButton();
                         tbSquare->SetGlyph(gear);
                         r2->AddChild(tbSquare);
                         r2->SetChildFixedMain(tbSquare, 32.f);
                         SetTip(tbSquare, L"纯图标 ToggleButton");
                         auto* tbLong = new ToggleButton();
                         tbLong->SetText(L"点我看选中动画");
                         tbLong->SetToggled(true);
                         r2->AddChild(tbLong);
                         c->AddChild(r2);
                         return c;
                     } });

    // ---- RepeatButton ----
    secs.push_back({ L"RepeatButton · 按住 600ms 后每 60ms 连发，适合 +/- 计数", L"", 56.f,
                     [row] {
                         auto* r = row(12.f);
                         auto* rb = new RepeatButton();
                         rb->SetText(L"按住 +10  →  0");
                         // 计数放控件外面：段被回收再建回来时不该接着上一轮的数字
                         auto n = std::make_shared<int>(0);
                         rb->SetOnPress([rb, n] {
                             *n += 10;
                             wchar_t buf[64];
                             swprintf_s(buf, L"按住 +10  →  %d", *n);
                             rb->SetText(buf);
                             rb->Invalidate();
                         });
                         r->AddChild(rb);
                         return r;
                     } });

    // ---- DropDownButton ----
    secs.push_back({ L"DropDownButton · 箭头贴右侧，点开直接弹菜单", L"", 56.f,
                     [row, chevron, filter, openMenu] {
                         auto* r = row(12.f);
                         auto* dd = new DropDownButton();
                         dd->SetText(L"排序方式");
                         dd->SetArrowGlyph(chevron);
                         dd->SetOnPress([openMenu, dd] { openMenu(dd); });
                         r->AddChild(dd);
                         auto* ddIcon = new DropDownButton();
                         ddIcon->SetGlyph(filter);
                         ddIcon->SetText(L"筛选");
                         ddIcon->SetArrowGlyph(chevron);
                         ddIcon->SetOnPress([openMenu, ddIcon] { openMenu(ddIcon); });
                         r->AddChild(ddIcon);
                         auto* ddDis = new DropDownButton();
                         ddDis->SetText(L"禁用");
                         ddDis->SetArrowGlyph(chevron);
                         ddDis->SetStateBit(ControlState::Disabled, true);
                         r->AddChild(ddDis);
                         return r;
                     } });

    // ---- SplitButton ----
    secs.push_back({ L"SplitButton · 主段执行、下拉段弹菜单，两段各自响应悬停", L"", 56.f,
                     [row, chevron, download, openMenu] {
                         auto* r = row(12.f);
                         auto* sp = new SplitButton();
                         sp->SetText(L"拆分按钮");
                         sp->SetArrowGlyph(chevron);
                         sp->SetOnPress([] { OutputDebugStringW(L"split main\n"); });
                         sp->SetOnDrop([openMenu, sp] { openMenu(sp); });
                         r->AddChild(sp);
                         auto* spIcon = new SplitButton();
                         spIcon->SetGlyph(download);
                         spIcon->SetText(L"导出");
                         spIcon->SetArrowGlyph(chevron);
                         spIcon->SetOnPress([] { OutputDebugStringW(L"split export\n"); });
                         spIcon->SetOnDrop([openMenu, spIcon] { openMenu(spIcon); });
                         r->AddChild(spIcon);
                         auto* spDis = new SplitButton();
                         spDis->SetText(L"禁用");
                         spDis->SetArrowGlyph(chevron);
                         spDis->SetStateBit(ControlState::Disabled, true);
                         r->AddChild(spDis);
                         return r;
                     } });

    // ---- ToggleSplitButton ----
    secs.push_back({ L"ToggleSplitButton · 下拉段切换选中，图标在「勾 / 箭头」之间互换", L"", 56.f,
                     [row, chevron, check] {
                         auto* r = row(12.f);
                         auto* ts = new ToggleSplitButton();
                         ts->SetText(L"自动保存");
                         ts->SetArrowGlyph(chevron);
                         ts->SetCheckGlyph(check);
                         r->AddChild(ts);
                         auto* tsOn = new ToggleSplitButton();
                         tsOn->SetText(L"自动保存（已开）");
                         tsOn->SetArrowGlyph(chevron);
                         tsOn->SetCheckGlyph(check);
                         tsOn->SetToggled(true);
                         r->AddChild(tsOn);
                         return r;
                     } });

    // ---- 变体 ----
    secs.push_back({ L"变体 · Primary / Secondary / Subtle / Transparent", L"", 56.f,
                     [row] {
                         auto* r = row(12.f);
                         const struct { const char* v; const wchar_t* t; } kV[] = {
                             { "primary", L"主按钮" }, { "secondary", L"次按钮" },
                             { "subtle", L"轻按钮" }, { "transparent", L"透明按钮" },
                         };
                         for (const auto& it : kV) {
                             auto* b = new Button();
                             b->SetText(it.t);
                             b->SetVariant(it.v);
                             if (it.v[0] == 's' && it.v[1] == 'e') g.probeBtn = b;
                             if (it.v[0] == 'p' && it.v[1] == 'r') g.probePrimary = b;
                             r->AddChild(b);
                         }
                         return r;
                     } });

    // ---- 纯图标按钮 ----
    secs.push_back({ L"纯图标按钮 · 32×32 方形，图标居中", L"", 44.f,
                     [row, undo, redo, gear, filter] {
                         auto* r = row(8.f);
                         const struct { uint32_t cp; const wchar_t* tip; } kIco[] = {
                             { undo, L"撤销" }, { redo, L"重做" }, { gear, L"设置" }, { filter, L"筛选" },
                         };
                         for (const auto& it : kIco) {
                             auto* b = new Button();
                             b->SetGlyph(it.cp);
                             b->SetVariant("subtle");
                             r->AddChild(b);
                             r->SetChildFixedMain(b, 32.f);
                             SetTip(b, it.tip);
                         }
                         return r;
                     } });

    // ---- AppBarButton 家族 ----
    secs.push_back({ L"AppBarButton · 图标在上、标签在下；分隔线切段；紧凑模式只剩图标", L"", 64.f,
                     [row, spacer] {
                         auto* r = row(2.f);
                         const struct { const wchar_t* label; uint32_t cp; } kBar[] = {
                             { L"新建", 61706 }, { L"编辑", 62430 }, { L"删除", 62285 }, { L"分享", 63152 },
                         };
                         for (const auto& it : kBar) {
                             auto* b = new AppBarButton();
                             b->SetLabel(it.label);
                             b->SetGlyph(it.cp);
                             r->AddChild(b);
                         }
                         spacer(r, 8.f);
                         auto* sep = new AppBarSeparator();
                         r->AddChild(sep);
                         r->SetChildCrossCenter(sep);
                         spacer(r, 10.f);
                         auto* at = new AppBarToggleButton();
                         at->SetLabel(L"固定");
                         at->SetGlyph(62978);
                         r->AddChild(at);
                         auto* at2 = new AppBarToggleButton();
                         at2->SetLabel(L"已固定");
                         at2->SetGlyph(62978);
                         at2->SetToggled(true);
                         r->AddChild(at2);
                         auto* disBar = new AppBarButton();
                         disBar->SetLabel(L"禁用");
                         disBar->SetGlyph(62285);
                         disBar->SetStateBit(ControlState::Disabled, true);
                         r->AddChild(disBar);
                         spacer(r, 10.f);
                         auto* compact = new AppBarButton();
                         compact->SetGlyph(61706);
                         compact->SetCompact(true);
                         compact->SetLabel(L"新建");
                         r->AddChild(compact);
                         return r;
                     } });

    auto* page = Add(new SectionPage());
    page->Arrange(Rect(L, 108.f, W, (std::max)(120.f, g.client.B() - 108.f - 8.f)));
    // 这一页自己就是滚动容器，宿主的整页滚动必须放过它
    g.pinned.push_back(page);
    page->SetGap(26.f);
    // 浮层按屏幕坐标摆，页内一滚就错位；滚一下就收起，和宿主滚动同一个策略
    page->SetOnScroll([] {
        if (!PopupHost::Instance().Empty()) PopupHost::Instance().CloseAllAnimated();
        g.tipTarget = nullptr;
    });
    page->SetSections(std::move(secs));
}

// 第四页：字段家族
void BuildFields() {
    float L = g.contentX, W = g.contentW, y = 108.f;
    uint32_t eye = 0;
    if (g_hasIcons) g_icons.Glyph(L"eye_24_regular", &eye);

    // ---- PasswordBox ----
    auto* s3 = Section(L"PasswordBox · 眼睛按钮切换明文，悬停有底");
    Layout(s3, L, y, W); y += 26.f;
    {
        auto* pw = Add(new PasswordBox());
        pw->SetPlaceholder(L"密码");
        pw->SetText(L"XGstudio2026");
        pw->SetEyeGlyphs(eye, eye);
        Layout(pw, L, y, 240.f, 32.f);
    }
    {
        auto* pw2 = Add(new PasswordBox());
        pw2->SetPlaceholder(L"还没填的密码");
        pw2->SetEyeGlyphs(eye, eye);
        Layout(pw2, L + 260.f, y, 240.f, 32.f);
    }
    {
        auto* pw3 = Add(new PasswordBox());
        pw3->SetText(L"禁用不可编辑");
        pw3->SetEyeGlyphs(eye, eye);
        pw3->SetStateBit(ControlState::Disabled, true);
        Layout(pw3, L + 520.f, y, 240.f, 32.f);
    }
    y += 44.f;

    // ---- NumberBox ----
    auto* s4 = Section(L"NumberBox · 上下步进，越界夹到 Range");
    Layout(s4, L, y, W); y += 26.f;
    {
        auto* nb = Add(new NumberBox());
        nb->SetRange(0, 100);
        nb->SetValue(42);
        Layout(nb, L, y, 240.f, 32.f);
    }
    {
        auto* nb2 = Add(new NumberBox());
        nb2->SetRange(0, 10);
        nb2->SetStep(0.5);
        nb2->SetValue(7.5);
        Layout(nb2, L + 260.f, y, 240.f, 32.f);
    }
    {
        auto* nb3 = Add(new NumberBox());
        nb3->SetValue(0);
        nb3->SetStateBit(ControlState::Disabled, true);
        Layout(nb3, L + 520.f, y, 240.f, 32.f);
    }
    y += 48.f;

    // ---- AutoSuggestBox ----
    auto* s5 = Section(L"AutoSuggestBox · 输入出建议，↑↓ 选择，回车落定，点外面收起");
    Layout(s5, L, y, W); y += 26.f;
    {
        auto* as = Add(new AutoSuggestBox());
        as->SetPlaceholder(L"搜索组件…");
        as->SetSuggestions({ L"Button 按钮", L"Checkbox 复选框", L"ComboBox 下拉框",
                             L"NumberBox 数字框", L"Slider 滑块", L"Switch 开关" });
        as->SetOnSubmitItem([](const std::wstring& v) { OutputDebugStringW(v.c_str()); });
        Layout(as, L, y, 360.f, 32.f);
    }
    y += 48.f;

    // ---- TimePicker ----
    auto* s6 = Section(L"TimePicker · 点开弹两列选择器，↑↓ 换小时、←→ 换分钟");
    Layout(s6, L, y, W); y += 26.f;
    {
        auto* tp = Add(new TimePicker());
        tp->SetGlyph(62174);   // clock_24_regular
        tp->SetTime(9, 30);
        tp->Arrange(Rect(L, y, 140.f, 32.f));
    }
    {
        auto* tp2 = Add(new TimePicker());
        tp2->SetGlyph(62174);
        tp2->SetTime(18, 5);
        tp2->SetStateBit(ControlState::Disabled, true);
        tp2->Arrange(Rect(L + 160.f, y, 140.f, 32.f));
    }
    y += 48.f;

    // ---- DatePicker ----
    auto* s7 = Section(L"DatePicker · 点开日历，翻月自动跨年，点日期即落定");
    Layout(s7, L, y, W); y += 26.f;
    {
        auto* dp = Add(new DatePicker());
        dp->SetGlyph(57935);   // calendar_ltr_24_regular
        dp->SetDate(2026, 12, 4);
        dp->Arrange(Rect(L, y, 170.f, 32.f));
    }
    {
        auto* dp2 = Add(new DatePicker());
        dp2->SetGlyph(57935);
        dp2->SetDate(2026, 1, 1);
        dp2->SetStateBit(ControlState::Disabled, true);
        dp2->Arrange(Rect(L + 190.f, y, 170.f, 32.f));
    }
    y += 48.f;

    // ---- ColorPicker ----
    auto* s8 = Section(L"ColorPicker · 点开色板，8 色相 × 5 明度加中性灰");
    Layout(s8, L, y, W); y += 26.f;
    {
        auto* cp = Add(new ColorPicker());
        cp->SetColor(Color::Hex(0xFF0F6CBD));
        cp->Arrange(Rect(L, y, 150.f, 32.f));
    }
    {
        auto* cp2 = Add(new ColorPicker());
        cp2->SetColor(Color::Hex(0xFF107C10));
        cp2->SetStateBit(ControlState::Disabled, true);
        cp2->Arrange(Rect(L + 170.f, y, 150.f, 32.f));
    }
    y += 48.f;
}

// 第五页：选择与浮层
void BuildOverlay() {
    float L = g.contentX, W = g.contentW, y = 108.f;
    uint32_t chevron = 0, check = 0, copy = 0, edit = 0, share = 0, del = 0, settings = 0;
    uint32_t bInfo = 0, bOk = 0, bWarn = 0, bErr = 0, bClose = 0;
    if (g_hasIcons) {
        g_icons.Glyph(L"chevron_down_24_regular", &chevron);
        if (!g_icons.Glyph(L"checkmark_24_regular", &check)) check = 62101;
        g_icons.Glyph(L"copy_24_regular", &copy);
        g_icons.Glyph(L"edit_24_regular", &edit);
        g_icons.Glyph(L"share_24_regular", &share);
        g_icons.Glyph(L"delete_24_regular", &del);
        g_icons.Glyph(L"settings_24_regular", &settings);
        g_icons.Glyph(L"info_24_regular", &bInfo);
        g_icons.Glyph(L"checkmark_circle_24_regular", &bOk);
        g_icons.Glyph(L"warning_24_regular", &bWarn);
        g_icons.Glyph(L"error_circle_24_regular", &bErr);
        g_icons.Glyph(L"dismiss_24_regular", &bClose);
    }

    // ---- ComboBox ----
    auto* s1 = Section(L"ComboBox（点开弹菜单，上下键直接换，回车落定，Esc 收起）");
    Layout(s1, L, y, W); y += 26.f;
    {
        auto* cb = Add(new ComboBox());
        cb->SetGlyphs(chevron, check);
        cb->SetItems({ L"每日", L"每周", L"每月", L"每季度" });
        cb->SetSelected(1);
        cb->SetOnChange([](int i) { OutputDebugStringW((L"combo picked " + std::to_wstring(i) + L"\n").c_str()); });
        cb->Arrange(Rect(L, y, 220.f, 32.f));
        // 截图调试：XGUI_SHOT_OPEN=1 时把第一个下拉展开，方便离线核对展开态
        {
            wchar_t ob[8] = {};
            if (GetEnvironmentVariableW(L"XGUI_SHOT_OPEN", ob, 8) > 0) cb->OpenDrop();
        }
    }
    {
        auto* cb2 = Add(new ComboBox());
        cb2->SetGlyphs(chevron, check);
        cb2->SetPlaceholder(L"未选择");
        cb2->SetItems({ L"浅色", L"深色", L"跟随系统" });
        cb2->Arrange(Rect(L + 240.f, y, 220.f, 32.f));
    }
    {
        auto* cb3 = Add(new ComboBox());
        cb3->SetGlyphs(chevron, check);
        cb3->SetItems({ L"禁用态" });
        cb3->SetSelected(0);
        cb3->SetStateBit(ControlState::Disabled, true);
        cb3->Arrange(Rect(L + 480.f, y, 180.f, 32.f));
    }
    y += 44.f;

    // ---- ComboBox 长列表：条目超过视口就该在左侧出滚动条 ----
    {
        auto* sLong = Section(L"ComboBox · 长列表（超出视口时左侧滚动）");
        Layout(sLong, L, y, W); y += 26.f;
        auto* cbl = Add(new ComboBox());
        cbl->SetGlyphs(chevron, check);
        cbl->SetItems({ L"京", L"津", L"冀", L"晋", L"蒙", L"辽", L"吉", L"黑",
                        L"沪", L"苏", L"浙", L"皖", L"闽", L"赣", L"鲁", L"豫" });
        cbl->SetSelected(9);
        cbl->Arrange(Rect(L, y, 220.f, 32.f));
        {
            wchar_t ob[8] = {};
            if (GetEnvironmentVariableW(L"XGUI_SHOT_OPEN2", ob, 8) > 0) cbl->OpenDrop();
        }
        y += 32.f + 20.f;
    }

    // ---- Menu ----
    auto* s2 = Section(L"Menu（图标 / 快捷键 / 勾选 / 分隔线 / 危险项）");
    Layout(s2, L, y, W); y += 26.f;
    {
        auto* trigger = Add(new Button());
        trigger->SetText(L"更多操作");
        trigger->SetVariant("secondary");
        Size w = trigger->Measure(Size{ 200.f, 40.f }, &g.r);
        trigger->Arrange(Rect(L, y, w.w, w.h));

        // 菜单挂在 Gallery 上活过 Build，这样重建页面时不会带着悬空 owner
        g.menu = std::make_unique<Menu>();
        g.menu->AttachTheme(&g.theme);
        g.menu->SetCheckGlyph(check);
        g.menu->AddItem(L"复制链接", copy);
        g.menu->AddItem(L"重命名", edit);
        g.menu->AddToggle(L"固定到开始屏幕", true, 0);
        g.menu->AddToggle(L"显示在导航栏", false, 0);
        g.menu->AddSeparator();
        g.menu->AddItem(L"分享", L"Ctrl+Shift+S", share);
        g.menu->AddItem(L"高级设置", settings);
        g.menu->SetEnabledItem(6, false);
        g.menu->AddSeparator();
        g.menu->AddItem(L"删除", del);
        g.menu->SetDanger(g.menu->Count() - 1, true);
        g.menu->SetOnPick([](size_t i) { OutputDebugStringW((L"menu picked " + std::to_wstring(i) + L"\n").c_str()); });
        trigger->SetOnPress([trigger] {
            if (g.menu->IsOpen()) { g.menu->Close(); return; }
            g.menu->SetAnchor(trigger->ScreenBounds());
            g.menu->Open();
        });
        SetTip(trigger, L"点开看菜单");
    }
    y += 44.f;

    // ---- MessageBar ----
    auto* s4 = Section(L"MessageBar（四态：信息 / 成功 / 警告 / 错误）");
    Layout(s4, L, y, W); y += 26.f;
    {
        struct BarDef { BarSeverity sev; const wchar_t* title; const wchar_t* text; };
        static const BarDef kBars[] = {
            { BarSeverity::Info, L"同步已开始", L"正在把 12 个组件同步到云端，大约需要两分钟。" },
            { BarSeverity::Success, L"构建成功", L"Release 配置，耗时 42 秒。" },
            { BarSeverity::Warning, L"图层未合并", L"检测到 3 个未使用的图层，可能影响呈现性能。" },
            { BarSeverity::Error, L"设备丢失", L"DXGI_ERROR_DEVICE_REMOVED，已自动重建。" },
        };
        for (int i = 0; i < 4; ++i) {
            if (std::find(g.hiddenBars.begin(), g.hiddenBars.end(), i) != g.hiddenBars.end())
                continue;
            const BarDef& d = kBars[i];
            auto* bar = Add(new MessageBar());
            bar->SetSeverity(d.sev);
            bar->SetTitle(d.title);
            bar->SetText(d.text);
            bar->SetGlyphs(bInfo, bOk, bWarn, bErr, bClose);
            bar->SetClosable(true);
            float h = bar->Measure(Size{ W, 1e6f }, &g.r).h;
            bar->Arrange(Rect(L, y, W, h));
            bar->SetOnClose([i] {
                g.hiddenBars.push_back(i);
                g.needRebuild = true;
            });
            y += h + 8.f;
        }
        y += 10.f;
    }

    // ---- Popover / Dialog（同一行，省地方）----
    auto* s5 = Section(L"Popover / Dialog（通用浮层 · 模态对话框）");
    Layout(s5, L, y, W); y += 26.f;
    {
        auto* popBtn = Add(new Button());
        popBtn->SetText(L"快捷设置");
        popBtn->SetVariant("secondary");
        Size w = popBtn->Measure(Size{ 200.f, 40.f }, &g.r);
        popBtn->Arrange(Rect(L, y, w.w, w.h));

        auto content = std::make_unique<Text>();
        content->SetText(L"同步频率：每周\n保留 30 天历史");
        content->SetSecondary(true);

        g.popover = std::make_unique<Popover>();
        g.popover->AttachTheme(&g.theme);
        g.popover->SetMaterial(g.matAcrylic);
        g.popover->SetContent(std::move(content));
        g.popover->SetCardWidth(240.f);
        g.popover->SetOwner(popBtn);
        g.popAnchor = popBtn;
        popBtn->SetOnPress([popBtn] {
            if (g.popover->IsOpen()) { g.popover->Close(); return; }
            g.popover->SetAnchor(popBtn->ScreenBounds());
            g.popover->Open();
        });
        SetTip(popBtn, L"点开看浮动面板");

        auto* dlgBtn = Add(new Button());
        dlgBtn->SetText(L"删除项目…");
        dlgBtn->SetVariant("secondary");
        w = dlgBtn->Measure(Size{ 200.f, 40.f }, &g.r);
        dlgBtn->Arrange(Rect(L + 240.f, y, w.w, w.h));
        dlgBtn->SetOnPress([] {
            auto dlg = std::make_unique<Dialog>();
            dlg->AttachTheme(&g.theme);
            dlg->SetTitle(L"删除这个项目？");
            dlg->SetText(L"这个项目和它的 1,284 个文件会被一起删掉，操作不能撤销。");
            dlg->SetButtons(true, true);
            dlg->SetPrimaryText(L"删除");
            dlg->SetOnPrimary([] { OutputDebugStringW(L"dialog primary\n"); });
            dlg->Open();
            g.dialog = std::move(dlg);
        });
        SetTip(dlgBtn, L"模态对话框，Esc 取消");
    }
    y += 52.f;

    // ---- 滚动行为 ----
    {
        auto* s10 = Section(L"滚动 · 内容一动浮层就收起，不留悬在半空的下拉");
        Layout(s10, L, y, W); y += 24.f;

        auto* note = Add(new Text());
        note->SetSecondary(true);
        note->SetWrap(true);
        note->SetText(
            L"浮层是按屏幕坐标摆位的，锚点一滚就对不上，所以这一版的选择是\"滚了就收起\"；"
            L"挂在控件身上的内联面板（比如 AutoSuggestBox 的建议列表）不受影响，跟着内容一起走。"
            L"这一块是为了让本页可以滚动才加的说明文字。");
        Layout(note, L, y, W - 120.f);
    }
}

void CopyToClipboard(const std::wstring& s) {
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    const size_t bytes = (s.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        if (void* p = GlobalLock(h)) {
            memcpy(p, s.c_str(), bytes);
            GlobalUnlock(h);
            // 成功后所有权归系统，不能再 GlobalFree
            if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h);
        } else {
            GlobalFree(h);
        }
    }
    CloseClipboard();
}

// 第七页：图标总览
// 设置页：深浅色 + 材质开关。改完不在这里重建（回调正在控件自己的代码里跑），
// 统一置 needRebuild 交给主循环。
void BuildSettings() {
    const float L = g.contentX;
    const float W = 560.f;
    float y = 112.f;

    // ---- 外观 ----
    auto* s1 = Section(L"外观 · 深浅色");
    Layout(s1, L, y, W); y += 24.f;
    {
        Radio* modes[2] = {};
        float x = L;
        for (int i = 0; i < 2; ++i) {
            auto* rd = Add(new Radio());
            rd->SetLabel(i == 0 ? L"浅色" : L"深色");
            rd->SetChecked((i == 1) == g.dark);
            Size want = rd->Measure(Size{ 160.f, 40.f }, &g.r);
            rd->Arrange(Rect(x, y, want.w, 20.f));
            x += want.w + 28.f;
            modes[i] = rd;
        }
        for (auto* r1 : modes) {
            r1->SetOnSelect([r1, modes]() {
                for (auto* r2 : modes) if (r2 != r1) r2->SetChecked(false);
                g.dark = (r1 == modes[1]);
                ApplyThemeColors();
                RegisterMaterials();
                g.needRebuild = true;
            });
        }
    }
    y += 20.f + 24.f;

    // ---- 窗口底材质 ----
    auto* s2 = Section(L"窗口底材质");
    Layout(s2, L, y, W); y += 24.f;
    {
        uint32_t chevron = 0, check = 0;
        if (g_hasIcons) {
            g_icons.Glyph(L"chevron_down_24_regular", &chevron);
            g_icons.Glyph(L"checkmark_24_regular", &check);
        }
        auto* cb = Add(new ComboBox());
        cb->SetGlyphs(chevron, check);
        cb->SetItems({ L"Mica", L"Mica Alt", L"关闭（纯色）" });
        cb->SetSelected(g.backdropKind);
        cb->SetOnChange([](int i) {
            g.backdropKind = i;
            RegisterMaterials();
            g.needRebuild = true;
        });
        cb->Arrange(Rect(L, y, 260.f, 32.f));
    }
    y += 32.f + 10.f;
    {
        auto* note = Add(new Text());
        note->SetSecondary(true);
        note->SetText(L"Mica 糊一次壁纸铺满整窗，缩放窗口不重算；"
                      L"Mica Alt 让壁纸色更明显，用于带选项卡的窗口。");
        Layout(note, L, y, W);
        y += 20.f + 24.f;
    }

    // ---- 浮层材质 ----
    auto* s3 = Section(L"浮层材质");
    Layout(s3, L, y, W); y += 24.f;
    {
        auto* sw = Add(new Switch());
        sw->SetOn(g.acrylicOn);
        sw->SetOnChange([](bool on) {
            g.acrylicOn = on;
            RegisterMaterials();
            g.needRebuild = true;
        });
        sw->Arrange(Rect(L, y + 2.f, 40.f, 20.f));
        g.probeSwitch = sw;

        auto* label = Add(new Text());
        label->SetText(L"Acrylic（浮层与卡片）");
        Layout(label, L + 52.f, y, W - 52.f);
    }
    y += 24.f + 10.f;
    {
        auto* note = Add(new Text());
        note->SetSecondary(true);
        note->SetText(L"Acrylic 每帧只糊浮层自己那一块，成本跟面板面积走。"
                      L"关掉之后浮层退回不透明卡片色。");
        Layout(note, L, y, W);
        y += 20.f + 24.f;
    }

    // ---- 说明 ----
    auto* s4 = Section(L"说明");
    Layout(s4, L, y, W); y += 24.f;
    {
        auto* note = Add(new Text());
        note->SetSecondary(true);
        note->SetText(L"材质是渲染器级能力：任何控件都能用 DrawList::Backdrop 挂一层，"
                      L"现在接的是窗口底（Mica）和第 5 页的 Popover（Acrylic）。");
        Layout(note, L, y, W);
    }
}

// ---------------------------------------------------------------- 列表与滚动

// 一行现值：内容由 lambda 现算，用来显示虚拟化的实时读数
class StatText : public Control {
public:
    StatText() : Control("stattext") {}
    void SetProvider(std::function<std::wstring()> f) { f_ = std::move(f); }
    Size Measure(const Size& a, Renderer*) override { return Size{ a.w, 22.f }; }
    void Paint(Renderer& r, DrawList& dl, const StyleSnapshot& st) override {
        if (!f_) return;
        TextSpec ts;
        ts.family = st.TextOf("font.family", L"Segoe UI");
        ts.size = 13.f;
        ts.ellipsis = true;
        dl.Text(r.AddText(f_(), ts, rect_.w), Rect(rect_.x, rect_.y + 3.f, rect_.w, 18.f),
                st.ColorOf("text.secondary", Color::Hex(0xFF5C5C5C)));
    }
private:
    std::function<std::wstring()> f_;
};

// 第六页：布局面板。整页交给一个 Grid 托管，六张卡片分别是
// Grid / WrapPanel / Canvas / StackPanel / Masonry / Flex 的对照 —— 这一页
// 本身就是"容器可以嵌套、子控件由容器布局"的实物证明。
void BuildLayoutPanels() {
    const float L = g.contentX, W = g.contentW;

    auto label = [](const wchar_t* t, float size, int weight, bool secondary) {
        auto* x = new Text();
        x->SetText(t);
        TextSpec s = x->Spec();
        s.size = size;
        s.weight = weight;
        x->SetSpec(s);
        x->SetSecondary(secondary);
        x->SetWrap(true);
        return x;
    };

    // 卡片壳：标题 / 说明 / 内容。padding 与间距都交给 StackPanel 自己算
    auto card = [&](const wchar_t* title, const wchar_t* note, Control* body) {
        auto* p = new StackPanel();
        p->SetPadding(Insets(16.f));
        p->SetGap(8.f);
        p->SetCard(true, 8.f);
        p->AddChild(label(title, 14.f, 600, false));
        p->AddChild(label(note, 12.f, 400, true));
        p->AddChild(body);
        return p;
    };

    auto chip = [](const wchar_t* text, const char* variant) {
        auto* b = new Button();
        b->SetText(text);
        b->SetVariant(variant);
        return b;
    };

    // ---- Grid：auto / * / 固定，外加一个跨列
    auto* gd = new Grid();
    gd->SetColumns("auto,*,84");
    gd->SetRows("auto,auto");
    gd->SetGap(8.f, 8.f);
    for (int i = 0; i < 4; ++i) {
        auto* b = chip(i == 0 ? L"auto" : (i == 1 ? L"*" : L"格"), i == 0 ? "primary" : "subtle");
        gd->AddChild(b);
        gd->SetCell(b, i / 3, i % 3);
        gd->SetCellStretch(b, false);
    }
    {
        auto* span = chip(L"colSpan = 2", "secondary");
        gd->AddChild(span);
        gd->SetCell(span, 1, 1, 1, 2);
        gd->SetCellStretch(span, false);
    }

    // ---- WrapPanel：标签按可用宽自动换行
    auto* wp = new WrapPanel();
    wp->SetGap(8.f, 8.f);
    {
        static const wchar_t* kTags[] = { L"错误", L"警告", L"成功", L"信息", L"中性",
                                          L"新", L"已归档", L"进行中", L"待评审", L"高优先级" };
        for (const wchar_t* t : kTags) {
            auto* tag = new Tag();
            tag->SetText(t);
            wp->AddChild(tag);
        }
    }

    // ---- Canvas：绝对定位，坐标自己给
    auto* cv = new Canvas();
    {
        struct Pos { float x, y; const wchar_t* t; const char* v; };
        static const Pos kPos[] = {
            { 0.f, 0.f, L"0, 0", "primary" },
            { 96.f, 44.f, L"96, 44", "secondary" },
            { 40.f, 96.f, L"40, 96", "subtle" },
        };
        for (const Pos& p : kPos) {
            auto* b = chip(p.t, p.v);
            cv->AddChild(b);
            cv->SetPosition(b, p.x, p.y);
        }
    }

    // ---- StackPanel：一维排布，垂直三段
    auto* vp = new StackPanel();
    vp->SetGap(8.f);
    vp->AddChild(chip(L"第一段", "primary"));
    vp->AddChild(chip(L"第二段", "secondary"));
    vp->AddChild(chip(L"第三段", "subtle"));

    // ---- MasonryPanel：最矮列优先，高度自己长
    auto* ms = new MasonryPanel();
    ms->SetColumns(3);
    ms->SetGap(10.f, 10.f);
    {
        // 便签高度靠"有没有说明、有没有标签"分成三档，文本一律不换行，
        // 高度才是确定的（换行会让同一批卡片每次量出不同高度）
        struct Note { const wchar_t* t; const wchar_t* d; bool tag; };
        static const Note kNotes[] = {
            { L"设计令牌", L"Neutral 阶对齐", true },
            { L"图标", nullptr, false },
            { L"迁移进度", L"27 / 86", false },
            { L"评审", L"圆角与描边", true },
            { L"字体", nullptr, false },
            { L"动效", L"缓动曲线统一", false },
            { L"阴影", L"两层，8px", true },
            { L"发布", L"下周 0.2", false },
        };
        for (const Note& n : kNotes) {
            auto* note = new StackPanel();
            note->SetCard(true, 6.f);
            note->SetPadding(Insets(10.f));
            note->SetGap(5.f);
            {
                auto* t = new Text();
                t->SetText(n.t);
                TextSpec s = t->Spec();
                s.size = 12.f;
                s.weight = 600;
                t->SetSpec(s);
                t->SetWrap(false);
                note->AddChild(t);
            }
            if (n.d) {
                auto* d = new Text();
                d->SetText(n.d);
                TextSpec s = d->Spec();
                s.size = 11.f;
                s.weight = 400;
                d->SetSpec(s);
                d->SetSecondary(true);
                d->SetWrap(false);
                note->AddChild(d);
            }
            if (n.tag) {
                auto* tg = new Tag();
                tg->SetText(L"待办");
                note->AddChild(tg);
                note->SetChildCrossCenter(tg);
            }
            ms->AddChild(note);
        }
    }

    // ---- FlexPanel：grow 吃剩余 + SpaceBetween 两端撑开
    auto* fx = new StackPanel();
    fx->SetGap(10.f);
    {
        auto* rowA = new FlexPanel();
        rowA->SetDirection(FlexPanel::Direction::Row);
        rowA->SetAlign(FlexPanel::Align::Center);
        rowA->SetGap(8.f, 8.f);
        auto* a1 = chip(L"固定", "subtle");
        auto* a2 = chip(L"固定", "subtle");
        auto* a3 = chip(L"grow = 1", "primary");
        rowA->AddChild(a1);
        rowA->AddChild(a2);
        rowA->AddChild(a3);
        rowA->SetGrow(a3, 1.f);
        fx->AddChild(rowA);

        auto* rowB = new FlexPanel();
        rowB->SetDirection(FlexPanel::Direction::Row);
        rowB->SetJustify(FlexPanel::Justify::SpaceBetween);
        rowB->SetAlign(FlexPanel::Align::Center);
        rowB->SetGap(8.f, 8.f);
        for (const wchar_t* t : { L"左", L"中", L"右" }) rowB->AddChild(chip(t, "secondary"));
        fx->AddChild(rowB);
    }

    // ---- ScrollView 横向：一排卡片宽过视口，左右能滚
    auto* hs = new ScrollView();
    hs->SetAxis(ScrollAxis::X);
    hs->SetFixedHeight(104.f);
    {
        auto* strip = new StackPanel();
        strip->SetOrientation(StackPanel::Orientation::Horizontal);
        strip->SetGap(10.f);
        static const wchar_t* kTitles[] = { L"一月", L"二月", L"三月", L"四月", L"五月", L"六月" };
        static const wchar_t* kValues[] = { L"1.2k", L"980", L"1.5k", L"2.1k", L"1.7k", L"2.4k" };
        for (int i = 0; i < 6; ++i) {
            auto* item = new StackPanel();
            item->SetCard(true, 6.f);
            item->SetPadding(Insets(10.f));
            item->SetGap(4.f);
            {
                auto* t = new Text();
                t->SetText(kTitles[i]);
                TextSpec s = t->Spec();
                s.size = 12.f;
                s.weight = 400;
                t->SetSpec(s);
                t->SetSecondary(true);
                t->SetWrap(false);
                item->AddChild(t);
            }
            {
                auto* v = new Text();
                v->SetText(kValues[i]);
                TextSpec s = v->Spec();
                s.size = 16.f;
                s.weight = 600;
                v->SetSpec(s);
                v->SetWrap(false);
                item->AddChild(v);
            }
            strip->AddChild(item);
            strip->SetChildFixedMain(item, 132.f);
        }
        hs->SetContent(strip);
    }

    // ---- Viewbox：原始尺寸排、绘制时整体缩放
    auto* vb = new Viewbox();
    vb->SetStretch(Viewbox::Stretch::Uniform);
    {
        // 内容用"按自身尺寸排"的容器：Canvas 的尺寸取最右下角，不会被可用宽拉满，
        // 这样自然尺寸小、格子大，才能看出缩放倍数
        auto* inner = new Canvas();
        auto* av = new Avatar();
        av->SetSource(L"assets\\avatar.png");
        av->SetSize(40.f);
        inner->AddChild(av);
        inner->SetPosition(av, 0.f, 0.f);
        auto* fl = chip(L"Fluent 2", "primary");
        inner->AddChild(fl);
        inner->SetPosition(fl, 48.f, 6.f);
        vb->AddChild(inner);
    }

    // ---- Grid 的轨道 min/max：中间夹住，余量再均分给两边
    auto* gm = new Grid();
    gm->SetColumns("*,*,*");
    gm->SetRows("auto,auto");
    gm->SetGap(8.f, 8.f);
    gm->SetColumnSize(0, 80.f, 0.f);    // 左边至少 80
    gm->SetColumnSize(1, 0.f, 96.f);    // 中间最多 96
    {
        auto* a = chip(L">= 80", "secondary");
        auto* b = chip(L"<= 96", "secondary");
        auto* c = chip(L"分余量", "secondary");
        gm->AddChild(a); gm->SetCell(a, 0, 0);
        gm->AddChild(b); gm->SetCell(b, 0, 1);
        gm->AddChild(c); gm->SetCell(c, 0, 2);

        // 第二行整行跨列，让这一格有高度：min/max 说的是列，行也吃同一套
        auto* d = chip(L"整行跨三列 · rows 用 auto", "subtle");
        gm->AddChild(d); gm->SetCell(d, 1, 0, 1, 3);
    }

    // 七个布局容器加一段说明会超出页面，整块塞进滚动容器：这也顺手证明了
    // 布局面板可以整体放进 ScrollView。
    const float pageH = (std::max)(320.f, g.client.h - 108.f - 16.f);
    auto* sv = Add(new ScrollView());
    sv->SetFixedHeight(pageH);

    auto* col = new StackPanel();   // 归 sv 所有，不进 g.owned
    col->SetGap(16.f);

    // 两列一行：一个 Grid 管一对卡片
    auto row = [&](Control* a, Control* b) {
        auto* g2 = new Grid();
        g2->SetColumns("1*,1*");
        g2->SetGap(16.f, 16.f);
        g2->AddChild(a);
        g2->AddChild(b);
        g2->SetCell(a, 0, 0);
        g2->SetCell(b, 0, 1);
        return g2;
    };

    auto* c1 = card(L"Grid · 行列轨道", L"\"auto,*,84\"：auto 看内容，星按权重分剩余，数字是固定 DIP。子控件跨列用 SetCell 的 colSpan。", gd);
    auto* c2 = card(L"WrapPanel · 自动换行", L"给多少宽就排多少，排不下换行，行高取行内最高。标签流、图标墙用它。", wp);
    auto* c3 = card(L"Canvas · 绝对定位", L"SetPosition 给坐标，自身尺寸取最右下角。要精确摆放、或做画布类视图时用。", cv);
    auto* c4 = card(L"StackPanel · 一维排布", L"最常用的一种：主轴一个接一个，交叉轴按内容。虚拟列表的每一项就是它。", vp);
    auto* c5 = card(L"MasonryPanel · 瀑布流", L"按\"当前最矮的那一列\"依次塞，列高只增不减。列宽可以给死，也可以只给列数均分。", ms);
    auto* c6 = card(L"FlexPanel · 弹性盒", L"grow 分主轴剩余，justify 管对齐，wrap 换行。不追求 CSS 全语义，只覆盖日常排布。", fx);
    auto* c7 = card(L"ScrollView · 横向滚动", L"SetAxis(ScrollAxis::X)：内容给死高度、宽度交给内容，滚轮或拖横条左右走。", hs);
    auto* c8 = card(L"Viewbox · 等比缩放", L"子控件按原始 DIP 量、原始 DIP 排，只在绘制时套缩放：字号、圆角、1px 描边一起缩，比例不会走样。", vb);
    auto* c9 = card(L"Grid · 轨道 min/max", L"SetColumnSize 给轨道上下限。中间夹到 96 之后，被让出来的余量会回头分给两边，不会留空缝。", gm);

    col->AddChild(row(c1, c2));
    col->AddChild(row(c3, c4));
    col->AddChild(row(c5, c6));
    col->AddChild(row(c8, c9));
    col->AddChild(c7);

    auto* note = label(
        L"这七个都继承 Panel：子控件的拥有权、主题继承、指针转发、递归绘制都在基类里，"
        L"所以可以随便互相嵌套，也可以整块塞进 ScrollView / VirtualStack / SectionPage。"
        L"坐标始终是绝对坐标，Arrange 时把父原点加上去。",
        12.f, 400, true);
    col->AddChild(note);

    // 卡片底：ScrollView 自己不开 card，免得和卡片的描边叠成两层
    sv->SetContent(col);
    Layout(sv, L, 108.f, W, pageH);
    {
        wchar_t dumpv[8] = {};
        if (GetEnvironmentVariableW(L"XGUI_DUMP", dumpv, 8) > 0) {
            FILE* f = nullptr;
            _wfopen_s(&f, L"dump_p5.txt", L"w");
            if (f) {
                fprintf(f, "root h=%.1f w=%.1f svH=%.1f maxOff=%.1f\n",
                        col->Bounds().h, col->Bounds().w, sv->Bounds().h, sv->MaxOffset());
                int i = 0;
                for (Control* c : col->Children())
                    fprintf(f, "  [%d] x=%.1f y=%.1f w=%.1f h=%.1f\n", i++, c->Bounds().x,
                            c->Bounds().y, c->Bounds().w, c->Bounds().h);
                fclose(f);
            }
        }
    }
    {
        wchar_t v[32] = {};
        if (GetEnvironmentVariableW(L"XGUI_SHOT_P5", v, 32) > 0)
            sv->ScrollTo((float)_wtof(v));
        if (GetEnvironmentVariableW(L"XGUI_SHOT_P5X", v, 32) > 0)
            hs->ScrollToX((float)_wtof(v));
    }
}

// 第十一页：折叠与路径。Expander / BreadcrumbBar / SelectorBar
void BuildStructureExtras() {
    const float L = g.contentX, W = g.contentW;

    // framed=true 是卡片：整块 16 内边距 + 底 + 描边。
    // framed=false 只把标题压 16，body 直接满宽（Expander 自己就是卡片）
    auto plate = [](const wchar_t* title, const wchar_t* note, Control* body, bool framed) {
        auto* p = new StackPanel();
        p->SetGap(8.f);
        auto* head = new StackPanel();
        head->SetGap(6.f);
        if (framed) {
            p->SetPadding(Insets(16.f));
            p->SetCard(true, 8.f);
        } else {
            head->SetPadding(Insets(16.f, 0.f, 16.f, 0.f));
        }
        auto* t = VText(14.f, 600, false, true);
        t->SetText(title);
        head->AddChild(t);
        auto* n = VText(12.f, 400, true, true);
        n->SetText(note);
        head->AddChild(n);
        p->AddChild(head);
        p->AddChild(body);
        return p;
    };
    auto card = [&](const wchar_t* title, const wchar_t* note, Control* body) {
        return plate(title, note, body, true);
    };

    // ---- Expander：一个默认展开、一个收起
    auto* exWrap = new StackPanel();
    exWrap->SetGap(12.f);
    {
        auto* ex1 = new Expander();
        ex1->SetHeader(L"外观与密度");
        {
            auto* body = new StackPanel();
            body->SetGap(6.f);
            for (const wchar_t* line : { L"界面缩放：100%", L"控件密度：标准（32 DIP 行高）",
                                         L"圆角：6 DIP，描边 1 DIP" }) {
                auto* t = VText(13.f, 400, false, true);
                t->SetText(line);
                body->AddChild(t);
            }
            ex1->SetContent(body);
        }
        ex1->SetIsExpanded(true);

        auto* ex2 = new Expander();
        ex2->SetHeader(L"高级：渲染后端");
        {
            auto* body = new StackPanel();
            body->SetGap(6.f);
            auto* t = VText(13.f, 400, true, true);
            t->SetText(L"Direct2D 1.1 + DirectComposition，材质走 Mica / Acrylic 烘焙链。");
            body->AddChild(t);
            ex2->SetContent(body);
        }

        exWrap->AddChild(ex1);
        exWrap->AddChild(ex2);
    }

    // ---- BreadcrumbBar：正常宽 / 窄到折叠
    auto* bcWrap = new StackPanel();
    bcWrap->SetGap(14.f);
    {
        auto* bc1 = new BreadcrumbBar();
        bc1->SetItems({ L"此电脑", L"文档", L"XGStudio", L"demo", L"gallery.cpp" });
        bcWrap->AddChild(bc1);

        auto* bc2 = new BreadcrumbBar();
        bc2->SetItems({ L"此电脑", L"文档", L"XGStudio-cpp-UI-Pro", L"include", L"xgui",
                        L"components", L"Expander.h" });
        auto* narrow = new Grid();
        narrow->SetColumns("240");
        narrow->SetRows("auto");
        narrow->AddChild(bc2);
        narrow->SetCell(bc2, 0, 0);
        bcWrap->AddChild(narrow);

        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"窄到放不下时只留首项和末项，中间变成省略号。");
        bcWrap->AddChild(tip);
    }

    // ---- SelectorBar：默认 + 等宽
    auto* sbWrap = new StackPanel();
    sbWrap->SetGap(18.f);
    {
        auto* sb1 = new SelectorBar();
        for (const wchar_t* t : { L"概览", L"活动记录", L"设置" }) sb1->AddItem(t);
        sb1->SetSelected(0);
        sbWrap->AddChild(sb1);

        auto* sb2 = new SelectorBar();
        sb2->SetEqualWidth(true);
        for (const wchar_t* t : { L"日", L"周", L"月" }) sb2->AddItem(t);
        sb2->SetSelected(1);
        sbWrap->AddChild(sb2);

        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"胶囊是一整块跟着选中项平移并变宽的，不是逐个切换底色。");
        sbWrap->AddChild(tip);
    }

    auto* col = new StackPanel();   // 页面根，展开动画靠它让位
    col->SetGap(16.f);
    // 这一块不套卡：两个 Expander 本身就是卡片，再包一层就成了双描边
    col->AddChild(plate(L"Expander · 折叠面板",
                        L"header 整行可点，右侧 chevron 从指右转到指下；内容高度是真动画，折叠时不占布局、不吃点击。",
                        exWrap, false));

    auto* row = new Grid();
    row->SetColumns("1.3*,1*");
    row->SetGap(16.f, 16.f);
    auto* cBc = card(L"BreadcrumbBar · 面包屑",
                     L"末项是当前位置，不可点；超宽时中间折叠成省略号。", bcWrap);
    auto* cSb = card(L"SelectorBar · 选择条",
                     L"胶囊整块滑动 + 变宽，可开等宽模式；选中项文字转 accent 并加半粗。", sbWrap);
    row->AddChild(cBc);
    row->AddChild(cSb);
    row->SetCell(cBc, 0, 0);
    row->SetCell(cSb, 0, 1);
    col->AddChild(row);

    auto* note = VText(12.f, 400, true, true);
    note->SetText(L"这三个都不靠子控件排布：Expander 继承 Panel（内容算它的子控件），"
                  L"BreadcrumbBar 和 SelectorBar 是自绘的普通 Control，命中区按项切。");
    col->AddChild(note);

    Add(col);
    Layout(col, L, 108.f, W);
}

// 第十二页：窗口壳与分页。TitleBar / PagerControl / PipsPager
void BuildWindowChrome() {
    const float L = g.contentX, W = g.contentW;

    auto plate = [](const wchar_t* title, const wchar_t* note, Control* body) {
        auto* p = new StackPanel();
        p->SetPadding(Insets(16.f));
        p->SetGap(8.f);
        p->SetCard(true, 8.f);
        auto* t = VText(14.f, 600, false, true);
        t->SetText(title);
        p->AddChild(t);
        auto* n = VText(12.f, 400, true, true);
        n->SetText(note);
        p->AddChild(n);
        p->AddChild(body);
        return p;
    };

    // ---- TitleBar ----
    auto* tbWrap = new StackPanel();
    tbWrap->SetGap(10.f);
    {
        auto* tbOut = VText(12.f, 400, true, true);
        tbOut->SetText(L"点上面的键，这里显示点了哪个。");

        auto* tb = new TitleBar();
        tb->SetTitle(L"XGStudio UI Pro");
        tb->SetSubtitle(L"组件画廊");
        tb->SetShowBack(true);
        if (g_hasIcons) {
            uint32_t cp = 0;
            if (g_icons.Glyph(L"apps_24_regular", &cp)) tb->SetIcon(cp);
        }
        tb->SetOnButton([tbOut](TitleBar::Button b) {
            tbOut->SetText((b == TitleBar::Button::Close)      ? L"点了关闭（演示不真关窗）"
                           : (b == TitleBar::Button::Minimize) ? L"点了最小化"
                           : (b == TitleBar::Button::Maximize) ? L"点了最大化 / 还原"
                                                               : L"点了返回");
            tbOut->Invalidate();
        });
        tbWrap->AddChild(tb);

        auto* tb2 = new TitleBar();
        tb2->SetTitle(L"设计稿 · 深色版");
        tb2->SetSubtitle(L"未保存");
        tb2->SetMaximized(true);   // 中间那颗变"还原"，图标也换成两个错位矩形
        tbWrap->AddChild(tb2);
        tbWrap->AddChild(tbOut);

        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"图标全是 Line 画的（10×10），不依赖图标字体有没有那几个字形。"
                     L"返回键、最小化、最大化、关闭都能点；悬停底色和关闭键的红色是连续的。");
        tbWrap->AddChild(tip);
    }

    // ---- PagerControl ----
    auto* pgWrap = new StackPanel();
    pgWrap->SetGap(14.f);
    {
        auto* readout = VText(12.f, 400, true, true);
        readout->SetText(L"第 6 页 / 共 10 页");

        auto* pg = new PagerControl();
        pg->SetPageCount(10);
        pg->SetPage(5);
        pg->SetOnPage([readout](int p) {
            readout->SetText(L"第 " + std::to_wstring(p + 1) + L" 页 / 共 10 页");
            readout->Invalidate();
        });
        pgWrap->AddChild(readout);
        pgWrap->AddChild(pg);

        auto* pg2 = new PagerControl();
        pg2->SetPageCount(5);
        pg2->SetPage(2);
        pgWrap->AddChild(pg2);

        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"7 页以内全列；超过之后常驻首末日、当前页左右各一页，中间断开处放省略号，"
                     L"断开只剩一页就直接显示那一页。");
        pgWrap->AddChild(tip);
    }

    // ---- PipsPager ----
    auto* pipsWrap = new StackPanel();
    pipsWrap->SetGap(14.f);
    {
        auto* readout = VText(12.f, 400, true, true);
        readout->SetText(L"第 10 点 / 共 20 点");

        auto* pips = new PipsPager();
        pips->SetPageCount(20);
        pips->SetPage(9);
        pips->SetOnPage([readout](int p) {
            readout->SetText(L"第 " + std::to_wstring(p + 1) + L" 点 / 共 20 点");
            readout->Invalidate();
        });
        pipsWrap->AddChild(readout);
        pipsWrap->AddChild(pips);

        auto* pips2 = new PipsPager();
        pips2->SetPageCount(4);
        pips2->SetPage(1);
        pips2->SetArrowButtons(false);
        pipsWrap->AddChild(pips2);

        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"当前页是 1.5 倍宽的胶囊；页数超过一屏时按当前页居中开窗，"
                     L"首尾自动贴边。箭头点到头就停在头，不会绕回去。");
        pipsWrap->AddChild(tip);
    }

    auto* col = new StackPanel();
    col->SetGap(16.f);
    col->AddChild(plate(L"TitleBar · 自绘标题栏",
                        L"左边返回键 + 图标 + 标题，右边三个系统键。真正去掉系统边框由 AppWindowTitleBar 负责，"
                        L"控件自己只管画和认出点了哪个键。",
                        tbWrap));

    // ---- MenuBar ----
    auto* mbWrap = new StackPanel();
    mbWrap->SetGap(10.f);
    {
        auto* readout = VText(12.f, 400, true, true);
        readout->SetText(L"从上面点一条命令，这里会显示你点了什么。");

        auto* mb = new MenuBar();
        mb->AddItem(L"文件", [readout](Menu& m) {
            m.AddItem(L"新建标签页", L"Ctrl+T");
            m.AddItem(L"打开文件…", L"Ctrl+O");
            m.AddToggle(L"自动保存", true);
            m.AddSeparator();
            m.AddItem(L"关闭", L"Ctrl+W");
            m.SetOnPick([readout](size_t i) {
                static const wchar_t* k[] = { L"新建标签页", L"打开文件…", L"自动保存", L"关闭" };
                readout->SetText(std::wstring(L"文件 › ") + (i < 4 ? k[i] : L"?"));
                readout->Invalidate();
            });
        });
        mb->AddItem(L"编辑", [readout](Menu& m) {
            m.AddItem(L"撤销", L"Ctrl+Z");
            m.AddItem(L"重做", L"Ctrl+Y");
            m.AddSeparator();
            m.AddItem(L"查找…", L"Ctrl+F");
            m.SetOnPick([readout](size_t i) {
                static const wchar_t* k[] = { L"撤销", L"重做", L"查找…" };
                readout->SetText(std::wstring(L"编辑 › ") + (i < 3 ? k[i] : L"?"));
                readout->Invalidate();
            });
        });
        mb->AddItem(L"视图", [readout](Menu& m) {
            m.AddItem(L"放大", L"Ctrl++");
            m.AddItem(L"缩小", L"Ctrl+-");
            m.AddItem(L"实际大小", L"Ctrl+0");
            m.SetOnPick([readout](size_t i) {
                static const wchar_t* k[] = { L"放大", L"缩小", L"实际大小" };
                readout->SetText(std::wstring(L"视图 › ") + (i < 3 ? k[i] : L"?"));
                readout->Invalidate();
            });
        });

        mbWrap->AddChild(mb);
        mbWrap->AddChild(readout);

        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"菜单开着的时候指针横着移到下一项，菜单直接换过去，不用再点一下。");
        mbWrap->AddChild(tip);
    }

    // ---- TabView ----
    auto* tvWrap = new StackPanel();
    tvWrap->SetGap(10.f);
    {
        auto* tv = new TabView();
        tv->SetAllowAddTab(true);

        auto makeBody = [](const wchar_t* title, const wchar_t* line) {
            auto* body = new StackPanel();
            body->SetPadding(Insets(16.f));
            body->SetGap(6.f);
            auto* t = VText(14.f, 600, false, true);
            t->SetText(title);
            body->AddChild(t);
            auto* d = VText(13.f, 400, true, true);
            d->SetText(line);
            body->AddChild(d);
            return body;
        };

        tv->AddTab(L"文档");
        tv->SetContent(0, makeBody(L"文档", L"每个标签的内容是随便一棵控件树，未选中的那份被摆成空矩形，不画也不吃点击。"));
        tv->AddTab(L"设置");
        tv->SetContent(1, makeBody(L"设置", L"切标签不会重建内容，控件状态（滚动位置、输入到一半的文本）都留着。"));
        tv->AddTab(L"关于");
        tv->SetContent(2, makeBody(L"关于", L"标签可以拖着横向换位置，也可以点叉关掉；关到没标签就空着。"));
        tv->SetSelectedIndex(0);

        tv->SetOnTabCloseRequested([tv](int i) { tv->RemoveTab(i); });
        tv->SetOnAddTabRequested([tv] {
            static int n = 0;
            const int idx = tv->AddTab(L"新标签 " + std::to_wstring(++n));
            auto* body = new StackPanel();
            body->SetPadding(Insets(16.f));
            auto* d = VText(13.f, 400, true, true);
            d->SetText(L"这是新建出来的标签，内容随便填。");
            body->AddChild(d);
            tv->SetContent(idx, body);
            tv->SetSelectedIndex(idx);
            // 标签变多了，让父容器把布局重跑一遍
            tv->InvalidateChildLayout(tv);
            tv->Arrange(tv->Bounds());
        });

        auto* tvBox = new Grid();
        tvBox->SetColumns("1*");
        tvBox->SetRows("250");
        tvBox->AddChild(tv);
        tvBox->SetCell(tv, 0, 0);

        tvWrap->AddChild(tvBox);
        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"底部那条强调色是选中的位置；标签多了会横向滚，切到看不见的标签会自动滚进来。");
        tvWrap->AddChild(tip);
    }

    // ---- CommandBarFlyout ----
    auto* cbWrap = new StackPanel();
    cbWrap->SetGap(12.f);
    {
        auto* readout = VText(12.f, 400, true, true);
        readout->SetText(L"点图标执行命令；点右边的“…”展开被收起来的那些。");

        struct CmdDef { const wchar_t* label; const wchar_t* icon; };
        static const CmdDef kWide[] = {
            { L"剪切", L"cut_24_regular" },   { L"复制", L"copy_24_regular" },
            { L"粘贴", L"clipboard_paste_24_regular" }, { L"分享", L"share_24_regular" },
            { L"删除", L"delete_24_regular" }, { L"重命名", L"edit_24_regular" },
        };
        static const CmdDef kNarrow[] = {
            { L"剪切", L"cut_24_regular" },   { L"复制", L"copy_24_regular" },
            { L"粘贴", L"clipboard_paste_24_regular" }, { L"分享", L"share_24_regular" },
            { L"删除", L"delete_24_regular" }, { L"重命名", L"edit_24_regular" },
        };

        auto buildBar = [&](const CmdDef* defs, int n, float h) {
            auto* bar = new CommandBarFlyout();
            for (int i = 0; i < n; ++i) {
                uint32_t cp = 0;
                if (g_hasIcons) g_icons.Glyph(defs[i].icon, &cp);
                bar->AddCommand(defs[i].label, cp, [readout, defs, i] {
                    readout->SetText(std::wstring(L"执行了：") + defs[i].label);
                    readout->Invalidate();
                });
            }
            auto* box = new Grid();
            box->SetColumns("1*");
            box->SetRows(std::to_string((int)h));
            box->AddChild(bar);
            box->SetCell(bar, 0, 0);
            return box;
        };

        cbWrap->AddChild(buildBar(kWide, (int)(sizeof(kWide) / sizeof(kWide[0])), 48.f));

        // 窄的那条：只给 180 宽，后面几条自动收进 "…"
        auto* narrowBox = new Grid();
        narrowBox->SetColumns("180");
        narrowBox->SetRows("48");
        auto* narrow = new CommandBarFlyout();
        for (int i = 0; i < (int)(sizeof(kNarrow) / sizeof(kNarrow[0])); ++i) {
            uint32_t cp = 0;
            if (g_hasIcons) g_icons.Glyph(kNarrow[i].icon, &cp);
            narrow->AddCommand(kNarrow[i].label, cp, [readout, i] {
                readout->SetText(L"窄条执行了第 " + std::to_wstring(i + 1) + L" 条");
                readout->Invalidate();
            });
        }
        narrowBox->AddChild(narrow);
        narrowBox->SetCell(narrow, 0, 0);
        cbWrap->AddChild(narrowBox);

        cbWrap->AddChild(readout);
        auto* tip = VText(12.f, 400, true, true);
        tip->SetText(L"上面全宽放得下就全显示；下面只给 180，放不下的收进 “…”，点开是一个 Menu。");
        cbWrap->AddChild(tip);
    }

    auto* row = new Grid();
    row->SetColumns("1*,1*");
    row->SetGap(16.f, 16.f);
    auto* cPg = plate(L"PagerControl · 页码", L"首末页常驻、当前页左右各一页，中间折叠。", pgWrap);
    auto* cPips = plate(L"PipsPager · 圆点", L"一排点 + 前后箭头，超出一屏按当前页开窗。", pipsWrap);
    row->AddChild(cPg);
    row->AddChild(cPips);
    row->SetCell(cPg, 0, 0);
    row->SetCell(cPips, 0, 1);
    col->AddChild(plate(L"MenuBar · 菜单栏",
                        L"一排菜单名字，点开是 Menu；开着时横移换菜单。", mbWrap));
    // TabView 得坐在页面底上：它的选中标签是三级实底，压在白卡里会跟卡底糊成一片
    {
        auto* tvBlock = new StackPanel();
        tvBlock->SetGap(8.f);
        tvBlock->SetPadding(Insets(0.f, 6.f, 0.f, 6.f));
        auto* tt = VText(14.f, 600, false, true);
        tt->SetText(L"TabView · 标签页");
        tvBlock->AddChild(tt);
        auto* tn = VText(12.f, 400, true, true);
        tn->SetText(L"标签栏 + 内容区，选中项是实底 + 上圆角；可关、可新建、可拖着重排。");
        tvBlock->AddChild(tn);
        tvBlock->AddChild(tvWrap);
        col->AddChild(tvBlock);
    }

    col->AddChild(row);

    col->AddChild(plate(L"CommandBarFlyout · 命令条",
                        L"紧凑图标按钮，放不下时尾巴收进 “…”。", cbWrap));

    auto* note = VText(12.f, 400, true, true);
    note->SetText(L"窗口壳这套的分工：TitleBar 是纯控件，能在页面上直接摆；"
                  L"AppWindowTitleBar 是给宿主窗口用的静态辅助，负责 NCCALCSIZE 和去掉系统标题栏。"
                  L"两者不互相绑，做演示和真接窗口互不影响。");
    col->AddChild(note);

    Add(col);
    Layout(col, L, 108.f, W);
}

void BuildLists() {
    const float L = g.contentX, W = g.contentW;
    float y = 108.f;

    const float leftW = (std::min)(500.f, (std::max)(320.f, W - 250.f));
    const float rightX = L + leftW + 28.f;
    const float rightW = (std::max)(180.f, W - leftW - 28.f);

    auto* s1 = Section(L"ListView · 12,000 项");
    Layout(s1, L, y, leftW);
    y += 24.f;

    // 滚动容器：固定高 420，内容比它长得多
    auto* sv = Add(new ScrollView());
    sv->SetFixedHeight(420.f);
    sv->SetCard(true);

    // 列表归 ScrollView 管（SetContent 转移所有权），这里只留裸指针读数据
    auto* list = new VirtualList();
    list->SetRowHeight(56.f);
    list->SetItemCount(12000);
    list->SetTitleProvider([](int i) {
        static const wchar_t* kKinds[] = { L"文档", L"图片", L"视频", L"音频", L"压缩包" };
        return std::wstring(kKinds[i % 5]) + L" · 项目 " + std::to_wstring(i + 1);
    });
    list->SetSubtitleProvider([](int i) {
        wchar_t b[96];
        swprintf_s(b, L"2026-12-%02d  ·  %d KB", (i % 28) + 1, 12 + (i * 37) % 900);
        return std::wstring(b);
    });
    list->SetNumberProvider([](int i) {
        std::wstring n = std::to_wstring(i + 1);
        while (n.size() < 4) n.insert(n.begin(), L'0');
        return n;
    });
    list->SetSelected(1);
    sv->SetContent(list);

    Layout(sv, L, y, leftW, 420.f);
    {
        wchar_t v[32] = {};
        if (GetEnvironmentVariableW(L"XGUI_SHOT_SV", v, 32) > 0)
            sv->ScrollTo((float)_wtof(v));
    }

    // ---- 右侧读数
    auto* s2 = Section(L"虚拟化读数");
    const float secW = rightW;
    float ry = 108.f;
    s2->Arrange(Rect(rightX, ry, secW, 20.f));
    ry += 28.f;

    auto* live = Add(new StatText());
    live->SetProvider([list] { return L"总项数   " + std::to_wstring(list->ItemCount()); });
    live->Arrange(Rect(rightX, ry, secW, 22.f));
    ry += 26.f;

    auto* rows = Add(new StatText());
    rows->SetProvider([list] { return L"实例行数   " + std::to_wstring(list->LiveRows()); });
    rows->Arrange(Rect(rightX, ry, secW, 22.f));
    ry += 26.f;

    auto* range = Add(new StatText());
    range->SetProvider([list] {
        return L"绘制区间   " + std::to_wstring(list->LastFirst() + 1) + L" - " +
               std::to_wstring(list->LastLast());
    });
    range->Arrange(Rect(rightX, ry, secW, 22.f));
    ry += 30.f;

    {
        auto* note = Add(new Text());
        note->SetSecondary(true);
        TextSpec ts = note->Spec();
        ts.size = 12.f;
        note->SetSpec(ts);
        note->SetWrap(true);
        note->SetText(L"列表不认识数据：给三个 (index -> 文本) 的回调就能画。"
                      L"槽位数按视口高度定，滚到第 12,000 行也只有十来个实例。");
        ry += Layout(note, rightX, ry, secW) + 20.f;
    }

    auto* s3 = Section(L"ScrollView");
    s3->Arrange(Rect(rightX, ry, secW, 20.f));
    ry += 28.f;
    {
        auto* note = Add(new Text());
        note->SetSecondary(true);
        TextSpec ts = note->Spec();
        ts.size = 12.f;
        note->SetSpec(ts);
        note->SetWrap(true);
        note->SetText(L"视口裁切 + 平滑跟随（55ms 指数）。滚动条浮在内容上，"
                      L"静止 2px、悬停 8px 并露出上下箭头，不占内容宽度；可拖、可点箭头步进、可点轨道翻页。");
        Layout(note, rightX, ry, secW);
    }
}

// ---------------------------------------------------------------- 虚拟滚动

namespace {

StackPanel* VCard() {
    auto* p = new StackPanel();
    p->SetPadding(Insets(16.f));
    p->SetGap(8.f);
    p->SetCard(true);
    return p;
}

Text* VText(float size, int weight, bool secondary, bool wrap) {
    auto* t = new Text();
    t->SetSecondary(secondary);
    t->SetWrap(wrap);
    TextSpec s = t->Spec();
    s.size = size;
    s.weight = weight;
    t->SetSpec(s);
    return t;
}

StackPanel* VRow(float gap) {
    auto* r = new StackPanel();
    r->SetOrientation(StackPanel::Orientation::Horizontal);
    r->SetGap(gap);
    return r;
}

Text* KidText(Control* c, int i) {
    const auto& k = c->Children();
    return i < (int)k.size() ? dynamic_cast<Text*>(k[(size_t)i]) : nullptr;
}

} // namespace

// 每种块自己组装一份控件树。子控件归 StackPanel 所有，不用另找地方挂。
Control* MakeBlock(int kind) {
    StackPanel* card = VCard();
    switch (kind) {
    case 0: {
        card->AddChild(VText(14.f, 600, false, false));
        card->AddChild(VText(12.f, 400, true, true));
        auto* row = VRow(8.f);
        auto* a = new Button();
        a->SetText(L"查看");
        auto* b = new Button();
        b->SetText(L"移除");
        row->AddChild(a);
        row->AddChild(b);
        card->AddChild(row);
        break;
    }
    case 1: {
        card->AddChild(VText(14.f, 600, false, false));
        auto* c1 = new Checkbox();
        c1->SetLabel(L"启用同步");
        auto* c2 = new Checkbox();
        c2->SetLabel(L"后台刷新");
        c2->SetChecked(true);
        card->AddChild(c1);
        card->AddChild(c2);
        auto* row = VRow(8.f);
        auto* t1 = new Tag();
        t1->SetText(L"已连接");
        auto* t2 = new Tag();
        t2->SetText(L"12 项");
        row->AddChild(t1);
        row->AddChild(t2);
        card->AddChild(row);
        break;
    }
    case 2: {
        card->AddChild(VText(14.f, 600, false, false));
        auto* inner = new ScrollView();
        inner->SetFixedHeight(180.f);
        inner->SetCard(true);
        auto* list = new VirtualList();
        list->SetRowHeight(40.f);
        list->SetItemCount(30);
        list->SetTitleProvider([](int i) { return L"子项 " + std::to_wstring(i + 1); });
        inner->SetContent(list);
        card->AddChild(inner);
        card->AddChild(VText(12.f, 400, true, false));
        break;
    }
    case 3: {
        card->AddChild(VText(14.f, 600, false, false));
        auto* bar = new ProgressBar();
        bar->SetValue(0.62f);
        card->AddChild(bar);
        card->AddChild(VText(12.f, 400, true, false));
        break;
    }
    default: {
        auto* row = VRow(8.f);
        for (int i = 0; i < 3; ++i) {
            auto* t = new Tag();
            t->SetText(L"标签");
            row->AddChild(t);
        }
        auto* more = new Button();
        more->SetText(L"更多");
        row->AddChild(more);
        card->AddChild(row);
        break;
    }
    }
    return card;
}

void BindBlock(int index, int kind, Control* c) {
    const std::wstring n = std::to_wstring(index + 1);
    switch (kind) {
    case 0:
        if (auto* t = KidText(c, 0)) t->SetText(L"数据卡 · 第 " + n + L" 块");
        if (auto* t = KidText(c, 1))
            t->SetText(L"每一块都是真控件：标题、说明、按钮各一个对象。滚出去不销毁，"
                       L"进池等下一块进来复用。");
        break;
    case 1:
        if (auto* t = KidText(c, 0)) t->SetText(L"同步选项 · 第 " + n + L" 块");
        break;
    case 2:
        if (auto* t = KidText(c, 0)) t->SetText(L"嵌套列表 · 第 " + n + L" 块");
        if (auto* t = KidText(c, 2))
            t->SetText(L"里面这层 ScrollView 自己会滚，滚到头才把滚轮交给外层。");
        break;
    case 3:
        if (auto* t = KidText(c, 0)) t->SetText(L"传输进度 · 第 " + n + L" 块");
        if (auto* t = KidText(c, 2))
            t->SetText(L"高度和别的块差很多，滚动位置按实测高度累加。");
        break;
    default:
        break;
    }
}

void BuildVirtual() {
    const float L = g.contentX, W = g.contentW;
    float y = 108.f;

    auto* s1 = Section(L"VirtualStack · 整页就是一个虚拟滚动列表");
    Layout(s1, L, y, W);
    y += 26.f;

    auto* sv = Add(new ScrollView());
    sv->SetFixedHeight(560.f);
    sv->SetCard(true);

    auto* vs = new VirtualStack();
    vs->SetItemCount(60);
    vs->SetGap(12.f);
    vs->SetEstimate(150.f);
    vs->SetKindProvider([](int i) { return i % 5; });
    // 没量过之前先给个估值：不同种的块高度差得很多，估准了滚动条才不抖
    vs->SetHeightProvider([](int i, float) -> float {
        switch (i % 5) {
        case 0: return 160.f;
        case 1: return 190.f;
        case 2: return 290.f;
        case 3: return 130.f;
        default: return 80.f;
        }
    });
    vs->SetCreator([](int i) { return MakeBlock(i % 5); });
    vs->SetBinder([](int i, Control* c) { BindBlock(i, i % 5, c); });
    sv->SetContent(vs);
    Layout(sv, L, y, W, 560.f);
    {
        wchar_t v[32] = {};
        if (GetEnvironmentVariableW(L"XGUI_SHOT_VS", v, 32) > 0)
            sv->ScrollTo((float)_wtof(v));
    }

    // 右侧读数贴在页头下面（不塞进列表，才能一直看见）
    const float rx = L + W - 210.f;
    float ry = 108.f;
    auto* live = Add(new StatText());
    live->SetProvider([vs] {
        return L"实例 " + std::to_wstring(vs->LiveCount()) + L" / 池 " +
               std::to_wstring(vs->PoolCount());
    });
    live->Arrange(Rect(rx, ry, 200.f, 22.f));
    ry += 24.f;
    auto* range = Add(new StatText());
    range->SetProvider([vs] {
        return L"块 " + std::to_wstring(vs->FirstVisible() + 1) + L" - " +
               std::to_wstring(vs->LastVisible());
    });
    range->Arrange(Rect(rx, ry, 200.f, 22.f));
}

void BuildIcons() {
    float L = g.contentX, W = g.contentW, y = 112.f;
    auto* status = Add(new Text());
    status->SetSecondary(true);
    status->SetText(L"");
    TextSpec st = status->Spec();
    st.size = 12.f;
    status->SetSpec(st);
    // 不能用 Layout：空串量出来宽度是 0，后面填了字也画不出来
    status->Arrange(Rect(L, y, 420.f, 20.f));

    auto* search = Add(new Input());
    search->SetPlaceholder(L"搜索：add / calendar / arrow / person");
    search->Arrange(Rect(L, y + 28.f, 340.f, 32.f));

    auto* prev = Add(new Button());
    prev->SetText(L"上一页");
    prev->SetOnPress([] { if (g_iconGrid) g_iconGrid->SetPage(g_iconGrid->Page() - 1); });
    prev->Arrange(Rect(L + 356.f, y + 28.f, 88.f, 32.f));

    auto* next = Add(new Button());
    next->SetText(L"下一页");
    next->SetOnPress([] { if (g_iconGrid) g_iconGrid->SetPage(g_iconGrid->Page() + 1); });
    next->Arrange(Rect(L + 452.f, y + 28.f, 88.f, 32.f));

    auto* grid = Add(new IconGrid());
    g_iconGrid = grid;
    grid->SetOnStatus([status, prev, next](const std::wstring& s) {
        status->SetText(s);
        // 页码变了就顺手同步翻页按钮的禁用态，免得第一页还能点"上一页"
        const int pc = g_iconGrid ? g_iconGrid->PageCount() : 1;
        const int pg = g_iconGrid ? g_iconGrid->Page() : 0;
        prev->SetStateBit(ControlState::Disabled, pg <= 0);
        next->SetStateBit(ControlState::Disabled, pg >= pc - 1);
    });
    grid->SetOnPick([](const std::wstring& name) { CopyToClipboard(name); });
    if (g_hasIcons) {
        grid->SetAll(g_icons.Names());
        grid->Report();
    }
    // 一屏 7 行，翻页而不是滚一堵墙
    grid->Arrange(Rect(L, y + 76.f, W, 7 * 68.f));

    {
        wchar_t pk[8] = {};
        if (GetEnvironmentVariableW(L"XGUI_SHOT_PICK", pk, 8) > 0)
            grid->ClickSlot(_wtoi(pk));
    }

    search->SetOnChange([=](const std::wstring& s) {
        if (g_iconGrid) g_iconGrid->SetFilter(s);
    });
}

void Paint(const Rect& dirty);
void ApplyScroll();

void BuildHeader(const wchar_t* title, const wchar_t* sub) {
    auto* t = Add(new Text());
    t->SetText(title);
    TextSpec s = t->Spec();
    s.size = 22.f;
    s.weight = 600;
    s.lineHeight = 28.f;
    t->SetSpec(s);
    Layout(t, g.contentX, 36.f, g.contentW);

    auto* d = Add(new Text());
    d->SetText(sub);
    d->SetSecondary(true);
    Layout(d, g.contentX, 72.f, g.contentW);

    // 页头不再钉在壳上：卡片一开就是内容区，标题得是卡片内容的第一行，
    // 跟着滚走才像 WinUI Gallery。滚动时它被卡片上沿裁掉，不会压在标题栏上。
}

void Build() {
    PopupHost::Instance().Attach(&g.r, g.client);
    // 顺序不能换：浮层的 owner 往往就是下面即将析构的控件，
    // 先把栈清空再销毁控件，否则 PopupHost 里留着野指针。
    if (g.menu) { g.menu->Close(); g.menu.reset(); }
    if (g.popover) { g.popover->Close(); g.popover.reset(); }
    if (g.dialog) { g.dialog->Close(); g.dialog.reset(); }
    if (g.tip) { g.tip->Close(); }
    PopupHost::Instance().CloseAll();
    g.all.clear();
    g.owned.clear();
    g.hot = -1;
    g.focused = nullptr;
    g.pressedCtrl = nullptr;
    g.tipTarget = nullptr;
    g.hoverCtrl = nullptr;
    g.tipWait = 0.f;
    g.tips.clear();
    g.pinned.clear();
    g_iconGrid = nullptr;
    g.probeBtn = nullptr;
    g.probePrimary = nullptr;
    g.contentX = 240.f;
    g.contentW = (std::max)(200.f, g.client.w - g.contentX - 32.f);
    g.contentTop = g.customFrame ? 32.f : 0.f;
    g.cardTop = g.contentTop + 8.f;
    g.barHot = false;
    g.barDrag = false;
    g.barBtn = -1;
    g.titleBar = nullptr;

    // 主题色与材质句柄必须先落地：下面构建页面时就要拿它去挂控件（Popover 等）。
    ApplyThemeColors();
    RegisterMaterials();

    // 左导航：条目顺序就是页码顺序，不要动，F1..F7 也靠它
    {
        struct ItemDef { const wchar_t* name; const wchar_t* icon; };
        static const ItemDef kItems[] = {
            { L"基础组件", L"text_description_24_regular" },
            { L"输入组件", L"options_24_regular" },
            { L"按钮家族", L"grid_24_regular" },
            { L"字段家族", L"apps_list_24_regular" },
            { L"选择与浮层", L"layer_24_regular" },
            { L"结构与导航", L"list_24_regular" },
            { L"列表与滚动", L"data_trending_24_regular" },
            { L"图标", L"sparkle_24_regular" },
            { L"虚拟滚动", L"apps_list_24_regular" },
            { L"设置", L"settings_24_regular" },
            { L"折叠与路径", L"chevron_down_24_regular" },
            { L"窗口与分页", L"window_24_regular" },
        };
        const int kCount = (int)(sizeof(kItems) / sizeof(kItems[0]));

        auto* nav = Add(new Nav());
        for (int i = 0; i < kCount; ++i) {
            uint32_t cp = 0;
            if (g_hasIcons) g_icons.Glyph(kItems[i].icon, &cp);
            nav->AddItem(kItems[i].name, cp);
        }
        if (g.page >= kCount) g.page = kCount - 1;
        nav->SetSelected(g.page);
        nav->SetOnSelect([](int i) {
            // 千万别在这里直接 Build()：nav 正在自己的 OnActivate 里跑，
            // Build() 会把它连同自己一起析构，返回时踩的就是已释放内存。
            g.page = i;
            g.pendingPage = i;
            g.needRebuild = true;
        });
        nav->Arrange(Rect(0.f, g.contentTop, 220.f, g.client.h - g.contentTop));
        g.nav = nav;
    }

    static const wchar_t* kTitles[] = {
        L"基础组件", L"输入组件", L"按钮家族", L"字段家族",
        L"选择与浮层", L"结构与导航", L"列表与滚动", L"图标", L"虚拟滚动", L"设置",
        L"折叠与路径", L"窗口与分页"
    };
    static const wchar_t* kSubs[] = {
        L"Text / Icon / Divider / Badge / Tag / PersonPicture / Skeleton / Spinner / ProgressRing / ProgressBar / Border / Image",
        L"Button / HyperlinkButton / Checkbox / Radio / Switch / Slider / Input",
        L"ToggleButton / RepeatButton / DropDownButton / SplitButton / ToggleSplitButton / AppBarButton",
        L"PasswordBox / NumberBox / AutoSuggestBox / TimePicker / DatePicker / ColorPicker",
        L"ComboBox / Menu / Popover / ToolTip / MessageBar / Dialog",
        L"Grid / WrapPanel / Canvas / StackPanel / Masonry / Flex · 父子布局地基（RelativePanel / Viewbox 待实现）",
        L"ListView（12,000 项槽位复用）/ ScrollView（裁切 + 平滑 + overlay 滚动条）",
        L"Fluent System Icons 全量浏览 · 按名字筛选 · 点击复制",
        L"VirtualStack · 卡片 / 按钮 / 选项 / 嵌套列表都是被回收的 item",
        L"深浅色 · 窗口底材质 · 浮层材质",
        L"Expander / BreadcrumbBar / SelectorBar · 高度动画与整块滑动的胶囊",
        L"TitleBar / AppWindowTitleBar / PagerControl / PipsPager · 窗口壳与分页"
    };
    BuildHeader(kTitles[g.page], kSubs[g.page]);

    switch (g.page) {
    case 0: BuildFoundation(); break;
    case 1: BuildInput(); break;
    case 2: BuildButtonsSections(); break;
    case 3: BuildFields(); break;
    case 4: BuildOverlay(); break;
    case 5: BuildLayoutPanels(); break;
    case 6: BuildLists(); break;
    case 7: BuildIcons(); break;
    case 8: BuildVirtual(); break;
    case 9: BuildSettings(); break;
    case 10: BuildStructureExtras(); break;
    case 11: BuildWindowChrome(); break;
    default: break;   // 占位页只有标题和副标题
    }

    // 记下原始位置并算出可滚范围。内容控件指"在内容区里的"，左导航不算。
    // 标题栏先建：它要一起进 baseRects，不然 ApplyScroll 的尺寸检查会直接放弃。
    // 自绘标题栏贴在客户区顶上，不进内容滚动（x=0 天然被 IsScrolled 排除）
    if (g.customFrame) {
        auto* tb = Add(new TitleBar());
        tb->SetTitle(L"XGStudio UI Pro · 组件画廊");
        uint32_t cp = 0;
        if (g_hasIcons && g_icons.Glyph(L"apps_24_regular", &cp)) tb->SetIcon(cp);
        tb->SetOnButton([](TitleBar::Button b) {
            HWND w = g.hwnd;
            if (!w) return;
            if (b == TitleBar::Button::Close) PostMessageW(w, WM_CLOSE, 0, 0);
            else if (b == TitleBar::Button::Minimize) ShowWindow(w, SW_MINIMIZE);
            else if (b == TitleBar::Button::Maximize)
                ShowWindow(w, IsZoomed(w) ? SW_RESTORE : SW_MAXIMIZE);
        });
        tb->Arrange(Rect(0.f, 0.f, g.client.w, 32.f));
        g.titleBar = tb;
    }

    g.scrollY = 0.f;
    g.scrollTarget = 0.f;
    g.baseRects.clear();
    g.baseRects.reserve(g.all.size());
    float bottom = 0.f;
    for (Control* c : g.all) {
        Rect b = c->Bounds();
        // 内容区整体让开标题栏：只在这里抬一次，页面代码不用管
        if (b.x >= g.contentX - 1.f) b.y += g.contentTop;
        g.baseRects.push_back(b);
        // 自己会滚的容器（SectionPage / ScrollView）不参与宿主的总高度
        if (std::find(g.pinned.begin(), g.pinned.end(), c) != g.pinned.end()) continue;
        if (b.x >= g.contentX - 1.f) bottom = (std::max)(bottom, b.B());
    }
    g.scrollMax = (std::max)(0.f, bottom + 24.f - g.client.B());

    // 页头不吃滚动，但要让开标题栏，单独摆一次
    if (g.contentTop > 0.f) {
        for (Control* c : g.pinned) {
            const Rect& b = c->Bounds();
            c->Arrange(Rect(b.x, b.y + g.contentTop, b.w, b.h));
        }
    }

    // 标题栏占位要立刻落到控件上（平时靠滚动那一步顺带排，这里 scrollY=0 不会触发）
    ApplyScroll();
}

// 内容区控件（左导航之外的都算）
inline bool IsScrolled(const Control* c) {
    if (std::find(g.pinned.begin(), g.pinned.end(), c) != g.pinned.end()) return false;
    return c->Bounds().x >= g.contentX - 1.f;
}

void ApplyScroll() {
    if (g.baseRects.size() != g.all.size()) return;
    for (size_t i = 0; i < g.all.size(); ++i) {
        Control* c = g.all[i];
        if (std::find(g.pinned.begin(), g.pinned.end(), c) != g.pinned.end()) continue;
        const Rect& b = g.baseRects[i];
        if (b.x < g.contentX - 1.f) continue;
        if (b.y + b.h < 0.f) continue;
        c->Arrange(Rect(b.x, b.y - g.scrollY, b.w, b.h));
    }
}

void ScrollTo(float y) {
    y = Clampf(y, 0.f, g.scrollMax);
    if (std::fabs(y - g.scrollTarget) < 0.01f) return;
    // 真浮层（ComboBox 下拉、Menu、Popover、Dialog）按屏幕坐标摆位，跟不上内容滚动。
    // 现在只有两个选择：跟着滚，或者滚一下就去掉。浮层跟着滚要么错位要么得重算锚点，
    // 这里统一"滚了就收起"——先关再滚，免得关的时候按旧坐标重绘一次。
    // 内联面板（AutoSuggestBox 的建议列表）挂在控件自己身上，天然跟着走，不在这里处理。
    HideTip();
    g.tipTarget = nullptr;
    // 用带退场动画的版本：浮层是缩小淡出的，不是"啪"一下没了
    PopupHost::Instance().CloseAllAnimated();
    // 只记目标，实际位移由主循环按 60fps 追。滚轮一次 72 DIP 直接瞬移的话，
    // 眼睛看到的是"跳一格"，那就是"卡"的来源；追帧之后是滑过去的。
    g.scrollTarget = y;
}

// ============================ 窗口级滚动条 ============================
// 静息时只是一根 2px 的细线（Win11 的观感），指针进右侧 12px 条带才展开成 8px，
// 并把上下两颗箭头露出来。箭头是 Win10/UWP 的做法，用户明确要，别删。
constexpr float kCardX = 220.f;       // 导航栏宽，卡片从这里开始
constexpr float kBarStripW = 12.f;

Rect CardRect() {
    if (g.client.w <= kCardX + 40.f || g.client.h <= g.cardTop + 40.f) return Rect();
    return Rect(kCardX, g.cardTop, g.client.R() - kCardX + 8.f, g.client.B() - g.cardTop + 8.f);
}

Rect BarStrip() {
    const float top = g.cardTop + 4.f;
    return Rect(g.client.R() - kBarStripW, top, kBarStripW, g.client.B() - top - 4.f);
}

// 滚动时该重画的区域：从卡片上沿开始算。页头已经搬进卡片里、跟着内容一起滚，
// 脏区要是还按旧的"页头下面 92"裁，往下滚再往上滚时页头那一段不会被重画，
// 结果就是半截标题糊在卡片上沿、或者干脆不出现。
Rect ScrollDirtyRect() {
    const Rect card = CardRect();
    if (!card.Empty()) return Rect(card.x, card.y, card.w, card.h);
    return Rect(g.contentX - 12.f, g.cardTop, g.client.w - g.contentX + 12.f,
                g.client.h - g.cardTop);
}

struct BarLayout {
    Rect strip, thumb, up, down;
    float travelTop = 0.f;   // thumb 能走的起点
    float travel = 0.f;      // thumb 能走的距离
    bool open = false;
    bool ok = false;
};

BarLayout BarGeom(bool open) {
    BarLayout b;
    if (g.scrollMax <= 0.f) return b;
    b.strip = BarStrip();
    if (b.strip.h < 48.f) return b;

    b.open = open;
    b.travelTop = b.strip.y + (open ? 12.f : 0.f);
    const float travelH = b.strip.h - (open ? 24.f : 0.f);
    const float viewH = b.strip.h;
    float thumbH = (std::max)(32.f, travelH * viewH / (viewH + g.scrollMax));
    if (thumbH > travelH) thumbH = travelH;
    b.travel = travelH - thumbH;
    const float k = Clampf(g.scrollY / g.scrollMax, 0.f, 1.f);
    const float w = open ? 8.f : 2.f;
    b.thumb = Rect(b.strip.CX() - w * 0.5f, b.travelTop + b.travel * k, w, thumbH);

    if (open) {
        b.up = Rect(b.strip.x, b.strip.y, kBarStripW, 12.f);
        b.down = Rect(b.strip.x, b.strip.B() - 12.f, kBarStripW, 12.f);
    }
    b.ok = true;
    return b;
}

void PaintBar(DrawList& dl) {
    const BarLayout b = BarGeom(g.barHot || g.barDrag);
    if (!b.ok) return;

    const Color rest = g.theme.ColorOf("scrollbar.thumb", Color::Black(0.22f));
    const Color hot = g.theme.ColorOf("scrollbar.thumb.hover", Color::Black(0.45f));
    Color c = b.open ? hot : rest;
    if (!b.open) c.a *= 0.9f;
    dl.FillRound(b.thumb, b.thumb.w * 0.5f, c);

    if (!b.open) return;
    // 展开态：一根 2px 轨道把上下箭头连起来，箭头用两条短线画（和 chevron 同一套）
    if (b.down.y > b.up.B())
        dl.FillRound(Rect(b.strip.CX() - 1.f, b.up.B(), 2.f, b.down.y - b.up.B()), 1.f,
                     Color::Black(g.dark ? 0.10f : 0.06f));
    const Color arrow = Color::Black(g.dark ? 0.75f : 0.55f);
    const float a = 4.f, cx = b.up.CX();
    const float cy = b.up.CY();
    dl.Line(Point(cx - a, cy + 2.f), Point(cx, cy - 2.f), 1.f, arrow);
    dl.Line(Point(cx, cy - 2.f), Point(cx + a, cy + 2.f), 1.f, arrow);
    const float cy2 = b.down.CY();
    dl.Line(Point(cx - a, cy2 - 2.f), Point(cx, cy2 + 2.f), 1.f, arrow);
    dl.Line(Point(cx, cy2 + 2.f), Point(cx + a, cy2 - 2.f), 1.f, arrow);
}

// 按下被滚动条吃掉就返回 true（宿主别再把它当内容点击）
bool BarDown(const Point& p) {
    if (g.scrollMax <= 0.f) return false;
    const Rect strip = BarStrip();
    if (!strip.Contains(p)) return false;
    g.barHot = true;
    const BarLayout b = BarGeom(true);
    if (!b.ok) return false;

    if (b.up.Contains(p)) {
        g.barBtn = 0;
        ScrollTo(g.scrollTarget - 96.f);
    } else if (b.down.Contains(p)) {
        g.barBtn = 1;
        ScrollTo(g.scrollTarget + 96.f);
    } else if (b.thumb.Inflate(2.f).Contains(p)) {
        g.barDrag = true;
        g.barGrab = p.y - b.thumb.y;
    } else {
        // 轨道空白：朝点击方向翻一屏
        ScrollTo(g.scrollTarget + (p.y < b.thumb.y ? -1.f : 1.f) * g.client.h * 0.9f);
    }
    Paint(strip.Inflate(4.f));
    return true;
}

bool BarMove(const Point& p) {
    if (g.scrollMax <= 0.f) return false;
    const Rect strip = BarStrip();
    const bool hot = strip.Contains(p);
    bool changed = false;
    if (hot != g.barHot) {
        g.barHot = hot;
        if (!hot) g.barBtn = -1;
        changed = true;
    }
    if (g.barDrag) {
        const BarLayout b = BarGeom(true);
        if (b.travel > 1.f) {
            ScrollTo(Clampf((p.y - g.barGrab - b.travelTop) / b.travel, 0.f, 1.f) * g.scrollMax);
            changed = true;
        }
    }
    if (changed) Paint(strip.Inflate(4.f));
    return g.barDrag || hot;
}

void Paint(const Rect& dirty) {
    g.dl.Reset();
    // Fluent 的窗口壳：导航栏不是一块独立面板，它和窗口底是同一层颜色，一路连过去。
    // 主内容区是一张压在右下角的卡片，右边和下边故意伸出窗口，所以只看得到左上那个圆角。
    // 叠了材质（Mica）的时候不填底色，把壁纸层让出来。
    if (g.r.Backdrop() == Renderer::kNoMaterial)
        g.dl.FillRect(g.client, g.theme.ColorOf("shell.bg", kBg));

    const Rect card = CardRect();
    if (!card.Empty()) {
        g.dl.FillRound(card, 8.f, g.theme.ColorOf("shell.card", kBg));
        g.dl.StrokeRound(card, 8.f, 1.f, g.theme.ColorOf("shell.card.stroke", kBg));
    }

    // 三层：内容层（裁到卡片，页头也在卡片里）→ 导航 → 浮层。
    // 裁到卡片而不是裁到"页头下面"：内容滚上去必须被卡片的上沿吃掉，
    // 否则会直接画到卡片外面、糊在壳色上（就是"穿透卡片"）。
    const Rect clip = card.Empty() ? g.client
                                   : Rect(card.x + 1.f, card.y + 1.f, card.w - 2.f, card.h - 2.f);
    g.dl.PushClip(clip);
    // 带内联面板的控件（AutoSuggestBox 建议列表）留到最后画，否则会被排在它后面的兄弟压穿
    // 脏区外的控件直接跳过：不生成命令、不做文本布局。局部刷新（悬停、按下、
    // 只滚内容区）时这一层能省掉大部分控件。
    auto paintPass = [&](bool scrolled, bool overlayOnly) {
        for (Control* c : g.all) {
            if (IsScrolled(c) != scrolled) continue;
            if (c->WantsOverlay() != overlayOnly) continue;
            if (!c->DamageBounds(g.r).Intersects(dirty)) continue;
            c->Paint(g.r, g.dl, c->Style());
        }
    };
    paintPass(true, false);
    paintPass(true, true);
    g.dl.PopClip();
    // 页头与左导航不参与滚动，也不吃内容层的裁剪
    paintPass(false, false);
    paintPass(false, true);

    // 滚动条：静息 2px 细线；指针进右侧条带才展开到 8px 并露出上下箭头。
    PaintBar(g.dl);

    PopupHost::Instance().Paint(g.r, g.dl);   // 浮层永远压在最上面
    g.r.Draw(g.dl, dirty);
    if (!g.skipPresent) g.r.Present();
}

// 命中：可交互的控件，或带悬停反馈的 Tag
Control* HitAt(const Point& p) {
    // 展开中的内联面板画在最上面，命中也要压过别人，不然点建议项会被下面的控件截走
    for (Control* c : g.all) {
        if (!c->WantsOverlay()) continue;
        if (c->HitBounds().Contains(p)) return c;
    }
    Control* best = nullptr;
    for (Control* c : g.all) {
        if (!c->HitBounds().Contains(p)) continue;
        // 禁用的控件不接指针：不给 hover、不给按下、光标也退回箭头。
        // 放在命中这一层统一挡，比每个控件自己判靠谱。
        if (c->Disabled()) continue;
        if (c->Interactive() || dynamic_cast<Tag*>(c)) best = c;
    }
    return best;
}

void SetHovered(Control* c) {
    Control* old = g.hoverCtrl;
    if (old == c) return;
    if (old) old->OnPointerLeave();
    g.hoverCtrl = c;
    Rect damage;
    for (Control* x : g.all) {
        bool want = (x == c);
        if (x->HasState(ControlState::Hovered) != want) {
            x->SetStateBit(ControlState::Hovered, want);
            damage = damage.Union(x->DamageBounds(g.r).Inflate(4.f));
        }
    }
    if (!damage.Empty()) Paint(damage);
}

void SetFocus(Control* c, bool viaKeyboard = false) {
    if (g.focused == c) {
        if (c) c->SetFocusVisible(viaKeyboard);
        return;
    }
    Control* old = g.focused;
    g.focused = c;
    Rect damage;
    if (old) { old->SetStateBit(ControlState::Focused, false); damage = damage.Union(old->DamageBounds(g.r).Inflate(4.f)); }
    if (c) {
        c->SetFocusVisible(viaKeyboard);
        c->SetStateBit(ControlState::Focused, true);
        damage = damage.Union(c->DamageBounds(g.r).Inflate(4.f));
    }
    if (!damage.Empty()) Paint(damage);
}

void MoveFocus(bool backward) {
    std::vector<Control*> items;
    for (Control* c : g.all) if (c->AcceptsPointer()) items.push_back(c);
    if (items.empty()) return;
    int cur = -1;
    for (size_t i = 0; i < items.size(); ++i) if (items[i] == g.focused) cur = (int)i;
    int n = (int)items.size();
    int next = backward ? (cur <= 0 ? n - 1 : cur - 1) : ((cur + 1) % n);
    SetFocus(items[next], true);
}

// 把 IME 组字窗和候选窗钉在光标下方。坐标是客户区物理像素，
// CaretRect() 是 DIP，必须乘 DPI 缩放。
void PlaceCompositionWindow(HWND hwnd) {
    Input* in = dynamic_cast<Input*>(g.focused);
    if (!in) return;
    HIMC himc = ImmGetContext(hwnd);
    if (!himc) return;
    Rect cr = in->CaretRect();
    POINT pt = { (LONG)lround(cr.x * g.r.Scale()), (LONG)lround((cr.y + cr.h) * g.r.Scale()) };
    COMPOSITIONFORM cf = {};
    cf.dwStyle = CFS_POINT;
    cf.ptCurrentPos = pt;
    ImmSetCompositionWindow(himc, &cf);
    CANDIDATEFORM cdf = {};
    cdf.dwStyle = CFS_CANDIDATEPOS;
    cdf.ptCurrentPos = pt;
    ImmSetCandidateWindow(himc, &cdf);
    ImmReleaseContext(hwnd, himc);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_NCCALCSIZE:
        // 自绘边框：客户区铺满整窗，最大化时按边框厚度补边（不然会漏到屏幕外）
        if (g.customFrame &&
            AppWindowTitleBar::HandleNcCalcSize(hwnd, (int)wp, (void*)lp, true))
            return 0;
        break;
    case WM_NCHITTEST: {
        LRESULT hit = DefWindowProcW(hwnd, msg, wp, lp);
        if (!g.customFrame || !g.titleBar) return hit;
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(hwnd, &pt);
        const Point p((float)pt.x, (float)pt.y);
        // 顶部 32 里，除了四个键以外都是拖拽区；双击最大化、拖到边缘吸附交给系统
        if (g.titleBar->IsDragArea(p)) return HTCAPTION;
        return hit;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_ACTIVATE:
        // Mica 跟着窗口激活态走：失焦去饱和、回到前台复原
        if (g.r.Ready()) {
            g.r.SetBackdropActive(LOWORD(wp) != WA_INACTIVE);
            Paint(g.client);
        }
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && g.r.Ready()) {
            RECT rc; GetClientRect(hwnd, &rc);
            g.r.Resize((int)(rc.right - rc.left), (int)(rc.bottom - rc.top), g.r.Dpi());
            g.client = g.r.ClientRect();
            Build();
            Paint(g.client);
        }
        return 0;
    case WM_MOUSEMOVE: {
        Point p((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
        if (PopupHost::Instance().PointerMove(p)) return 0;   // 浮层里的事件不往页面传
        if (BarMove(p)) {
            // 条带也算窗口内：登记离开事件，否则从条带直接滑出窗口时收不到 MOUSELEAVE，
            // 滚动条会一直停在展开态。
            if (!g.tracking) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                g.tracking = true;
            }
            return 0;
        }
        Control* hit = HitAt(p);
        if (hit != g.tipTarget) {
            HideTip();
            g.tipTarget = hit;
        }
        SetHovered(hit);
        // 悬停控件自己也要知道鼠标在哪（Nav 的高亮靠这个）
        if (hit) hit->OnPointerMove(p);
        // 拖动中的控件（Slider）要收到移动事件
        if (g.pressedCtrl && g.pressedCtrl != hit) {
            g.pressedCtrl->OnPointerMove(p);
            Paint(g.pressedCtrl->DamageBounds(g.r).Inflate(4.f));
        }
        if (!g.tracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            g.tracking = true;
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g.tracking = false;
        if (g.barHot) {
            g.barHot = false;
            g.barBtn = -1;
            if (!g.barDrag) Paint(BarStrip().Inflate(4.f));
        }
        SetHovered(nullptr);
        // 鼠标直接溜出窗口时收不到 MOUSEMOVE，提示会一直挂在屏幕上
        HideTip();
        g.tipTarget = nullptr;
        return 0;
    case WM_SETCURSOR: {
        if (LOWORD(lp) == HTCLIENT) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            Control* c = HitAt(Point((float)pt.x, (float)pt.y));
            int kind = c ? c->CursorKind() : 0;
            LPCWSTR id = kind == 1 ? IDC_HAND : (kind == 2 ? IDC_IBEAM : IDC_ARROW);
            SetCursor(LoadCursor(nullptr, id));
            return TRUE;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    case WM_LBUTTONDOWN: {
        Point p((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
        if (BarDown(p)) return 0;                             // 点在滚动条上：拖 thumb / 点箭头 / 翻页
        Control* hit = HitAt(p);
        HideTip();
        if (PopupHost::Instance().PointerDown(p, hit)) {
            if (!g.dirtyAcc.Empty()) { Rect d = g.dirtyAcc; g.dirtyAcc = Rect(); Paint(d); }
            return 0;
        }
        SetFocus(hit);
        g.pressedCtrl = hit;
        if (hit) {
            hit->SetStateBit(ControlState::Pressed, true);
            hit->OnPointerDown(p);
            Rect d = hit->DamageBounds(g.r).Inflate(4.f);
            Paint(d);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        Point p((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
        if (g.barDrag || g.barBtn >= 0) {
            g.barDrag = false;
            g.barBtn = -1;
            Paint(BarStrip().Inflate(4.f));
            return 0;
        }
        if (PopupHost::Instance().PointerUp(p)) {
            if (!g.dirtyAcc.Empty()) { Rect d = g.dirtyAcc; g.dirtyAcc = Rect(); Paint(d); }
            return 0;
        }
        Control* pc = g.pressedCtrl;
        g.pressedCtrl = nullptr;
        if (pc) {
            pc->SetStateBit(ControlState::Pressed, false);
            pc->OnPointerUp(p);
            if (HitAt(p) == pc) pc->OnActivate();
            Paint(pc->DamageBounds(g.r).Inflate(6.f));
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(hwnd, &pt);
        const float d = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        if (PopupHost::Instance().Wheel(Point((float)pt.x, (float)pt.y), d)) {
            Paint(g.client);
            return 0;
        }
        // 容器先吃：滚动容器/虚拟化列表在自己的矩形里接管滚轮
        const Point wp((float)pt.x, (float)pt.y);
        if (Control* hit = HitAt(wp)) {
            if (hit->OnWheel(wp, d)) { Paint(g.client); return 0; }
        }
        // 内容区滚动（导航栏上滚也照滚，符合直觉）。基准取 target 不是当前值：
        // 平滑追帧时连滚几格才不会被"还没追上的距离"吃掉
        if (g.scrollMax > 0.f) ScrollTo(g.scrollTarget - d * 72.f);
        return 0;
    }
    case WM_KEYDOWN: {
        if (PopupHost::Instance().Key((int)wp)) {
            if (!g.dirtyAcc.Empty()) { Rect d = g.dirtyAcc; g.dirtyAcc = Rect(); Paint(d); }
            return 0;
        }
        if (wp == VK_ESCAPE) PostQuitMessage(0);
        if (wp == VK_F12) g.r.SavePng(g.page == 0 ? L"gallery.png" : L"gallery-input.png");
        if (wp >= VK_F1 && wp <= VK_F10) {
            int page = (int)(wp - VK_F1);
            if (page != g.page) {
                g.page = page;
                g.hiddenBars.clear();
                Build();
                Paint(g.client);
            }
            return 0;
        }
        if (wp == VK_TAB) {
            MoveFocus(GetKeyState(VK_SHIFT) != 0);
            return 0;
        }
        // 焦点控件优先：输入框要吃掉方向键、退格、回车、Ctrl+C/V
        if (g.focused) {
            g.focused->OnKeyDown((int)wp);
            Paint(g.focused->DamageBounds(g.r).Inflate(4.f));
            if (dynamic_cast<Input*>(g.focused)) return 0;
        }
        if (wp == VK_RETURN || wp == VK_SPACE) {
            if (g.focused) { g.focused->OnActivate(); Paint(g.focused->DamageBounds(g.r).Inflate(6.f)); }
            return 0;
        }
        return 0;
    }
    case WM_CHAR:
        if (PopupHost::Instance().Char((wchar_t)wp)) return 0;
        if (g.focused && wp >= 32) {
            g.focused->OnChar((wchar_t)wp);
            Paint(g.focused->DamageBounds(g.r).Inflate(4.f));
        }
        return 0;
    case WM_IME_STARTCOMPOSITION:
        PlaceCompositionWindow(hwnd);
        return 0;
    case WM_IME_COMPOSITION: {
        Input* in = dynamic_cast<Input*>(g.focused);
        HIMC himc = ImmGetContext(hwnd);
        if (in && himc) {
            LONG rlen = (lp & GCS_RESULTSTR)
                            ? ImmGetCompositionStringW(himc, GCS_RESULTSTR, nullptr, 0) : 0;
            if (rlen > 0) {
                std::wstring s((size_t)(rlen / (LONG)sizeof(wchar_t)), L'\0');
                ImmGetCompositionStringW(himc, GCS_RESULTSTR, s.data(), rlen);
                in->CommitText(s);
            }
            LONG clen = (lp & GCS_COMPSTR) ? ImmGetCompositionStringW(himc, GCS_COMPSTR, nullptr, 0) : 0;
            if (clen > 0) {
                std::wstring s((size_t)(clen / (LONG)sizeof(wchar_t)), L'\0');
                ImmGetCompositionStringW(himc, GCS_COMPSTR, s.data(), clen);
                in->SetComposition(s);
            } else if (lp & GCS_COMPSTR) {
                in->SetComposition(L"");
            }
            ImmReleaseContext(hwnd, himc);
            PlaceCompositionWindow(hwnd);
            Paint(in->DamageBounds(g.r).Inflate(6.f));
        }
        return 0;
    }
    case WM_IME_ENDCOMPOSITION:
        if (Input* in = dynamic_cast<Input*>(g.focused)) {
            in->SetComposition(L"");
            Paint(in->DamageBounds(g.r).Inflate(6.f));
        }
        return 0;
    case WM_IME_CHAR:
        return 0;   // 结果串已在 WM_IME_COMPOSITION 里提交
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

// 崩溃现场落地：Release 挂掉只会剩一个 0xc0000005 偏移量，对不到自己写的哪一行。
// 日志写在 exe 旁边，记模块 RVA 和栈回溯。
static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* ep) {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring log = std::wstring(path) + L".crash.log";
    FILE* f = nullptr;
    if (_wfopen_s(&f, log.c_str(), L"a, ccs=UTF-8") == 0 && f) {
        auto base = (uintptr_t)GetModuleHandleW(nullptr);
        auto addr = (uintptr_t)ep->ExceptionRecord->ExceptionAddress;
        fwprintf(f, L"\n=== code=0x%08X  rva=0x%llX\n",
                 (unsigned)ep->ExceptionRecord->ExceptionCode,
                 (unsigned long long)(addr - base));
        void* frames[48] = {};
        USHORT n = CaptureStackBackTrace(0, 48, frames, nullptr);
        for (USHORT i = 0; i < n; ++i)
            fwprintf(f, L"  #%02u rva=0x%llX\n", i,
                     (unsigned long long)((uintptr_t)frames[i] - base));
        fclose(f);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    SetUnhandledExceptionFilter(CrashFilter);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"XGUIGalleryWnd";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, wc.lpszClassName, L"XGStudio UI Pro · 组件画廊",
                                WS_OVERLAPPEDWINDOW, 120, 50, 1100, 800, nullptr, nullptr, inst,
                                nullptr);
    if (!hwnd) return 1;
    g.hwnd = hwnd;
    // 默认自绘边框（去系统标题栏 + 客户区顶上画 TitleBar）。
    // XGUI_TITLEBAR=0 可以退回系统标题栏，对比用。
    {
        wchar_t tb[8] = {};
        const bool sysFrame =
            GetEnvironmentVariableW(L"XGUI_TITLEBAR", tb, 8) > 0 && tb[0] == L'0';
        g.customFrame = !sysFrame && AppWindowTitleBar::ExtendIntoTitleBar(hwnd);
    }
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

    // 任何控件状态变了（包括 Radio 组内互斥去清兄弟）都进来报一声，末尾统一重绘。
    // 早先靠"谁触发谁重绘"，兄弟控件要等到下一次别的原因重绘才刷新，看起来像卡了十秒。
    Control::SetDirtyHook([](Control* c) {
        g.dirtyAcc = g.dirtyAcc.Union(c->DamageBounds(g.r).Inflate(3.f));
    });

    // 浮层开/关一律整块重绘：遮罩一进一出，局部擦不干净
    PopupHost::Instance().SetInvalidateHook([](const Rect& d) {
        g.dirtyAcc = g.dirtyAcc.Union(d);
    });

    Build();
    Paint(g.client);
    // XGUI_SHOT_HIDDEN=1：连 ShowWindow 都不做。窗口建出来但不显示，
    // 桌面不会闪一下，帧耗时照样能测（绘制在显示之前就已经跑过一帧了）。
    {
        wchar_t hb[8] = {};
        if (GetEnvironmentVariableW(L"XGUI_SHOT_HIDDEN", hb, 8) == 0) ShowWindow(hwnd, SW_SHOW);
    }

    // 无干扰截图模式：XGUI_SHOT_PAGE=5 XGUI_SHOT_FILE=out.png
    // 不抢前台焦点、直接跑一帧存 PNG 就退出，省得反复用真实鼠标点窗口。
    {
        wchar_t pageBuf[16] = {};
        wchar_t fileBuf[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"XGUI_SHOT_PAGE", pageBuf, 16) > 0) {
            g.page = _wtoi(pageBuf);
            g.hiddenBars.clear();
            // 外观初值也可以用环境变量压：XGUI_SHOT_DARK / XGUI_SHOT_BD / XGUI_SHOT_AC
            {
                wchar_t b[8] = {};
                g.dark = GetEnvironmentVariableW(L"XGUI_SHOT_DARK", b, 8) > 0;
                if (GetEnvironmentVariableW(L"XGUI_SHOT_BD", b, 8) > 0) g.backdropKind = _wtoi(b);
                g.acrylicOn = !(GetEnvironmentVariableW(L"XGUI_SHOT_AC", b, 8) > 0 && _wtoi(b) == 0);
            }
            // 截图时窗口没被激活，材质要按"激活态"出图，否则截出来是灰的。
            // XGUI_SHOT_INACTIVE=1 反过来，专门截非激活态做对照。
            {
                wchar_t ib[8] = {};
                const bool inactive = GetEnvironmentVariableW(L"XGUI_SHOT_INACTIVE", ib, 8) > 0;
                g.r.SetBackdropActive(!inactive);
            }
            Build();
            // XGUI_SHOT_SWITCH=dark|light：先按当前外观建一页，再真的切一次主题并重建。
            // 截图路径原本在 Build 之前就把外观定死了，走不到"点设置页开关"那条路，
            // 深色切换的崩溃只能靠这个复现。
            {
                wchar_t sb[16] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_SWITCH", sb, 16) > 0) {
                    g.dark = (wcscmp(sb, L"dark") == 0);
                    ApplyThemeColors();
                    RegisterMaterials();
                    Build();
                }
            }
            // XGUI_SHOT_BAR=1：把窗口滚动条摆成"悬停展开"态，核对 8px 条 + 上下箭头
            {
                wchar_t bb[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_BAR", bb, 8) > 0) g.barHot = true;
            }
            // XGUI_SHOT_PAGER=n：把第一个 PagerControl 翻到第 n 页，核对"点完仍然画得出来"
            {
                wchar_t pb[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_PAGER", pb, 8) > 0) {
                    // 分页控件都埋在卡片 / StackPanel 里，得递归找
                    std::function<PagerControl*(Control*)> find = [&](Control* c) -> PagerControl* {
                        if (auto* pg = dynamic_cast<PagerControl*>(c)) return pg;
                        for (Control* ch : c->Children()) {
                            if (auto* pg = find(ch)) return pg;
                        }
                        return nullptr;
                    };
                    PagerControl* pg = nullptr;
                    for (Control* c : g.all) {
                        if ((pg = find(c)) != nullptr) break;
                    }
                    if (pg) pg->SetPage(_wtoi(pb));
                }
            }
            // XGUI_SHOT_SUGGEST=1：展开建议面板。放在滚动之前，才能验证"展开后再滚"的行为
            {
                wchar_t gb[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_SUGGEST", gb, 8) > 0) {
                    for (Control* c : g.all) {
                        if (auto* a = dynamic_cast<AutoSuggestBox*>(c)) {
                            SetFocus(a);
                            a->SetOpen(true);
                            break;
                        }
                    }
                }
            }
            // XGUI_SHOT_POP=1：摊开第 5 页那个 Popover，用来核对 Acrylic
            {
                wchar_t pb[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_POP", pb, 8) > 0 && g.popover && g.popAnchor) {
                    g.popover->SetAnchor(g.popAnchor->ScreenBounds());
                    g.popover->Open();
                }
            }
            // XGUI_SHOT_MENU=1：直接开第一个下拉按钮的菜单，用来核对菜单入场
            {
                wchar_t mb[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_MENU", mb, 8) > 0 && g.popMenu) {
                    for (Control* c : g.all) {
                        if (auto* d = dynamic_cast<DropDownButton*>(c)) {
                            g.popMenu->SetAnchor(d->ScreenBounds());
                            g.popMenu->Open();
                            d->SetExpanded(true);
                            break;
                        }
                    }
                }
            }
            // XGUI_SHOT_STATE=hover|press：把"次按钮"挂成对应状态，离线核对悬停/按下色。
            // 状态动画靠下面的 Tick 推到稳态，不用额外处理。
            {
                wchar_t st[16] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_STATE", st, 16) > 0) {
                    bool press = wcscmp(st, L"press") == 0;
                    bool hover = wcscmp(st, L"hover") == 0;
                    if (press || hover) {
                        // 次按钮和主按钮一起挂，同一张图里能直接比两种底色的按压
                        for (Button* b : { g.probeBtn, g.probePrimary }) {
                            if (!b) continue;
                            b->SetStateBit(press ? ControlState::Pressed : ControlState::Hovered, true);
                        }
                    }
                }
            }
            // XGUI_SHOT_SCROLL=n：先把内容往下滚 n DIP，用来核对长页面下半截。
            // 走 ScrollTo 而不是直接改 scrollY，这样"滚动收起浮层"的行为也一并被测到。
            // 页面内容自己包在 ScrollView 里时（第 5、6 页这种），宿主那层滚不动，
            // 就直接跳页面里的那个 ScrollView。
            {
                wchar_t sb[16] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_SCROLL", sb, 16) > 0) {
                    const float y = (float)_wtoi(sb);
                    if (g.scrollMax > 0.f) {
                        // 截图不跑主循环，平滑追帧不会发生：直接落到目标位置
                        ScrollTo(Clampf(y, 0.f, g.scrollMax));
                        g.scrollY = g.scrollTarget;
                        ApplyScroll();
                    } else {
                        // 页面内容自己包在 ScrollView 里：找出能滚的那个，直接跳。
                        // 先看 pinned，再看全量控件表（第 5/6 页的容器在 g.owned 里）。
                        ScrollView* target = nullptr;
                        for (Control* c : g.pinned) {
                            auto* sv = dynamic_cast<ScrollView*>(c);
                            if (sv && sv->MaxOffset() > 0.f) { target = sv; break; }
                        }
                        if (!target) {
                            for (Control* c : g.all) {
                                auto* sv = dynamic_cast<ScrollView*>(c);
                                if (sv && sv->MaxOffset() > 0.f) { target = sv; break; }
                            }
                        }
                        if (target) target->ScrollTo(y);
                    }
                }
            }
            // XGUI_SHOT_SMOOTH=a,b：按主循环的平滑节奏从 a 滚到 b（每帧只重画卡片），
            // 用来复现"一边滚一边局部重画"才暴露的问题（脏区漏算、页头没跟上之类）。
            {
                wchar_t sm[32] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_SMOOTH", sm, 32) > 0) {
                    int a = 0, b = 0;
                    swscanf_s(sm, L"%d,%d", &a, &b);
                    auto run = [&](float target) {
                        ScrollTo(Clampf(target, 0.f, g.scrollMax));
                        for (int i = 0; i < 200; ++i) {
                            const float k = 1.f - std::exp(-0.05f / 0.05f);
                            float next = g.scrollY + (g.scrollTarget - g.scrollY) * k;
                            if (std::fabs(next - g.scrollTarget) <= 0.4f) next = g.scrollTarget;
                            g.scrollY = next;
                            ApplyScroll();
                            Paint(ScrollDirtyRect());
                            if (std::fabs(g.scrollY - g.scrollTarget) <= 0.15f) break;
                        }
                    };
                    run((float)a);
                    run((float)b);
                }
            }
            // XGUI_SHOT_SCROLL2=n：先画一帧在当前滚动位置，再滚到 n 画第二帧。
            // 复现"往下滚再往上滚"这种跨帧才暴露的问题（缓存、重排、裁切残留）。
            {
                wchar_t sb[16] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_SCROLL2", sb, 16) > 0) {
                    Paint(g.client);
                    const float y = Clampf((float)_wtoi(sb), 0.f, g.scrollMax);
                    ScrollTo(y);
                    g.scrollY = g.scrollTarget;
                    ApplyScroll();
                }
            }
            // XGUI_SHOT_TIP=1：把第一条提示直接挂出来，方便离线核对提示的外观
            {
                wchar_t tb[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_TIP", tb, 8) > 0 && !g.tips.empty()) {
                    if (!g.tip) {
                        g.tip = std::make_unique<ToolTip>();
                        g.tip->AttachTheme(&g.theme);
                    }
                    g.tip->SetText(g.tips[0].second);
                    g.tip->SetAnchor(g.tips[0].first->ScreenBounds());
                    g.tip->SetPlacement(0);
                    g.tip->Open();
                }
            }
            // XGUI_SHOT_ARROW=1：把第一个 DropDownButton 置成展开态，核对箭头翻转
            {
                wchar_t ab[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_ARROW", ab, 8) > 0) {
                    for (Control* c : g.all) {
                        if (auto* d = dynamic_cast<DropDownButton*>(c)) {
                            d->SetExpanded(true);
                            break;
                        }
                    }
                }
            }
            // 展开动画要先推到位，否则第一帧 alpha=0，浮层看着像没打开。
            // XGUI_SHOT_TICKS=n 只推 n 帧，用来抓进场过程中的中间态。
            int ticks = 12;
            {
                wchar_t tk[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_TICKS", tk, 8) > 0) ticks = _wtoi(tk);
                if (ticks < 1) ticks = 1;
                // XGUI_SHOT_RAW=1：不要这层"补几帧全量重画"。局部重画的残留（幽灵字、
            // 脏区漏算）会被全量重画擦掉，想复现就必须停在最后一帧局部刷新上。
                wchar_t rw[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_RAW", rw, 8) > 0) ticks = 0;
            }
            for (int i = 0; i < ticks; ++i) {
                // Tick 只管子类自己的东西（Spinner 旋转之类），hover/press 这类
                // 连续量在 TickAnimation 里推进——只调 Tick 的话状态色永远停在起点
                for (Control* c : g.all) {
                    c->Tick(0.05f);
                    c->TickAnimation(0.05f);
                }
                PopupHost::Instance().Tick(0.05f);
                Paint(g.client);
            }
            // XGUI_SHOT_CLOSE=1：进场跑完之后再关掉，只推 XGUI_SHOT_TICKS 帧（默认 1），
            // 用来抓退场中间态。退场全程 100ms，一帧 50ms，所以 n=1 大约走到一半。
            {
                wchar_t cb[8] = {};
                if (GetEnvironmentVariableW(L"XGUI_SHOT_CLOSE", cb, 8) > 0) {
                    int n = 1;
                    wchar_t tk[8] = {};
                    if (GetEnvironmentVariableW(L"XGUI_SHOT_TICKS", tk, 8) > 0) n = _wtoi(tk);
                    if (n < 1) n = 1;
                    PopupHost::Instance().CloseAllAnimated();
                    for (int i = 0; i < n; ++i) {
                        PopupHost::Instance().Tick(0.05f);
                        Paint(g.client);
                    }
                }
            }
            // XGUI_SHOT_BENCH=n：连跑 n 帧全量重绘，把平均/最慢帧耗时写到 .bench.txt。
            // 控件多的时候光看画面判断不出卡不卡，这个数才是准的。
            {
                wchar_t bb[16] = {};
                int n = 0;
                if (GetEnvironmentVariableW(L"XGUI_SHOT_BENCH", bb, 16) > 0) n = _wtoi(bb);
                if (n > 0) {
                    // XGUI_SHOT_BENCH_SCROLL=1：每帧都换一个滚动位置（±9 DIP 来回），
                    // 测的是"一直在滚"的帧耗时，比静止重绘更接近真实体感
                    bool scrollBench = false;
                    {
                        wchar_t sb[8] = {};
                        scrollBench = GetEnvironmentVariableW(L"XGUI_SHOT_BENCH_SCROLL", sb, 8) > 0;
                    }
                    auto* scrollPage =
                        g.pinned.empty() ? nullptr : dynamic_cast<ScrollView*>(g.pinned.front());
                    const int contentLen =
                        (int)(g.scrollMax > 0.f
                                  ? g.scrollMax
                                  : (scrollPage ? scrollPage->MaxOffset() : 0.f));
                    g.skipPresent = true;
                    double sum = 0.0, worst = 0.0, drawSum = 0.0;
                    double backSum = 0.0, cmdsSumMs = 0.0, preSum = 0.0, endSum = 0.0;
                    uint64_t cmdSum = 0, skipSum = 0;
                    for (int i = 0; i < n; ++i) {
                        if (scrollBench && contentLen > 0) {
                            // 三角波来回滚，避免一直同一方向到底就停住
                            const int period = contentLen * 2;
                            int pos = (i * 9) % period;
                            if (pos > contentLen) pos = period - pos;
                            if (g.scrollMax > 0.f) {
                                g.scrollY = (float)pos;
                                g.scrollTarget = g.scrollY;
                                ApplyScroll();
                            } else if (scrollPage) {
                                scrollPage->ScrollTo((float)pos);
                            }
                        }
                        g.r.ResetFrameStats();
                        const auto t0 = std::chrono::high_resolution_clock::now();
                        Paint(g.client);
                        const auto t1 = std::chrono::high_resolution_clock::now();
                        const double ms =
                            std::chrono::duration<double, std::milli>(t1 - t0).count();
                        sum += ms;
                        if (ms > worst) worst = ms;
                        const auto& st = g.r.GetStats();
                        drawSum += st.lastCpuMs;
                        backSum += st.backdropMs;
                        cmdsSumMs += st.cmdsMs;
                        preSum += st.preMs;
                        endSum += st.endDrawMs;
                        cmdSum += st.drawCalls;
                        skipSum += st.cmdsSkipped;
                    }
                    g.skipPresent = false;
                    wchar_t out[MAX_PATH] = {};
                    if (GetEnvironmentVariableW(L"XGUI_SHOT_BENCH_FILE", out, MAX_PATH) == 0)
                        wcscpy_s(out, L".bench.txt");
                    FILE* f = nullptr;
                    if (_wfopen_s(&f, out, L"w") == 0 && f) {
                        wchar_t line[320];
                        // avg = Paint 全程；draw = Renderer::Draw 那一段（真实 D2D 开销）
                        // backdrop = 其中 Mica 底；cmds = 其中命令执行；build = 控件遍历 + 生成命令
                        swprintf_s(line,
                                   L"page=%d controls=%d frames=%d avg=%.3fms worst=%.3fms "
                                   L"draw=%.3fms build=%.3fms backdrop=%.3fms execcmds=%.3fms "
                                   L"pre=%.3fms enddraw=%.3fms cmds=%.0f skipped=%.0f\n",
                                   g.page, (int)g.all.size(), n, sum / n, worst, drawSum / n,
                                   sum / n - drawSum / n, backSum / n, cmdsSumMs / n, preSum / n,
                                   endSum / n, (double)cmdSum / n, (double)skipSum / n);
                        fputws(line, f);
                        fclose(f);
                    }
                }
            }
            if (GetEnvironmentVariableW(L"XGUI_SHOT_FILE", fileBuf, MAX_PATH) > 0)
                g.r.SavePng(fileBuf);
            DestroyWindow(hwnd);
            return 0;
        }
        if (GetEnvironmentVariableW(L"XGUI_SHOT_FILE", fileBuf, MAX_PATH) > 0) {
            Paint(g.client);
            g.r.SavePng(fileBuf);
            DestroyWindow(hwnd);
            return 0;
        }
    }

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
        if (dt > 0.1f) dt = 0.1f;   // 卡了一下别让动画一帧跳到终点

        // 平滑滚动：指数逼近目标（时间常数 50ms，快起慢收），一帧走掉大半
        if (std::fabs(g.scrollY - g.scrollTarget) > 0.15f) {
            const float k = 1.f - std::exp(-dt / 0.05f);
            float next = g.scrollY + (g.scrollTarget - g.scrollY) * k;
            if (std::fabs(next - g.scrollTarget) <= 0.4f) next = g.scrollTarget;
            g.scrollY = next;
            ApplyScroll();
            g.dirtyAcc = g.dirtyAcc.Union(ScrollDirtyRect());
        }

        if (g.needRebuild) {
            g.needRebuild = false;
            if (g.pendingPage >= 0) {
                g.hiddenBars.clear();
                g.pendingPage = -1;
            }
            Build();
            Paint(g.client);
        }
        if (!g.dirtyAcc.Empty()) {
            Rect d = g.dirtyAcc;
            g.dirtyAcc = Rect();
            Paint(d);
        }

        // 用真实光标位置校正悬停状态。鼠标不动的时候收不到 WM_MOUSEMOVE，
        // 而系统可能补发一个假的 WM_MOUSELEAVE，光靠消息会让 hover 半路掉色。
        {
            POINT cur;
            if (GetCursorPos(&cur) && ScreenToClient(hwnd, &cur)) {
                Control* live = HitAt(Point((float)cur.x, (float)cur.y));
                if (live != g.hoverCtrl) SetHovered(live);
            }
        }

        // 悬停 700ms 才出提示；鼠标一动（tipTarget 变了）上面已经把它收了
        if (g.tipTarget && PopupHost::Instance().Empty() && !(g.tip && g.tip->IsOpen())) {
            if (const std::wstring* t = TipOf(g.tipTarget)) {
                g.tipWait += dt;
                if (g.tipWait >= 0.7f) {
                    if (!g.tip) {
                        g.tip = std::make_unique<ToolTip>();
                        g.tip->AttachTheme(&g.theme);
                    }
                    g.tip->SetText(*t);
                    g.tip->SetAnchor(g.tipTarget->ScreenBounds());
                    g.tip->SetPlacement(0);
                    g.tip->Open();
                }
            }
        }

        Rect tickDamage;
        for (Control* c : g.all) {
            // 滚出视口的控件不该继续跑动画：ProgressRing / Spinner 是永久的，
            // 不挡一下的话翻到下面那一页还在满帧重绘上面看不见的东西。
            if (!c->Bounds().Intersects(g.client)) continue;
            bool moved = c->TickAnimation(dt);   // 高度过渡 + 悬停/按下淡入
            if (c->Tick(dt)) moved = true;
            if (moved) tickDamage = tickDamage.Union(c->DamageBounds(g.r).Inflate(2.f));
        }
        if (!tickDamage.Empty()) Paint(tickDamage);

        if (PopupHost::Instance().Tick(dt)) {
            Rect d = PopupHost::Instance().Damage();
            if (!d.Empty()) Paint(d);
        }

        MsgWaitForMultipleObjects(0, nullptr, FALSE,
                                  (tickDamage.Empty() && std::fabs(g.scrollY - g.scrollTarget) < 0.2f)
                                      ? 32
                                      : 4,
                                  QS_ALLINPUT);
    }

    // 不调 CoUninitialize：渲染器与主题对象是全局的，析构在 main 返回之后。
    // COM 先反初始化，D3D/DWrite/WIC 的释放路径就会踩到已经拆掉的公寓，直接 0xC0000005。
    return 0;
}


