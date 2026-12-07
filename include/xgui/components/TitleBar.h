// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// TitleBar：自绘标题栏。左边返回键 + 图标 + 标题，右边最小化 / 最大化 / 关闭。
// 图标全用 Line 画（10x10），和 Win11 一样是矢量，不依赖图标字体里有没有那几个字形。
//
// 它只负责"画 + 认出点了哪个键"，真正把系统标题栏去掉、把拖拽区接到
// WM_NCHITTEST 是 AppWindowTitleBar 干的活，两件事分开才不会互相绑死。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class TitleBar : public Control {
public:
    enum class Button { None, Back, Minimize, Maximize, Close };

    TitleBar();

    void SetTitle(std::wstring t) {
        title_ = std::move(t);
        Invalidate();
    }
    const std::wstring& Title() const { return title_; }

    // 标题后面跟一段浅色说明（文档名、项目名之类）
    void SetSubtitle(std::wstring t) {
        subtitle_ = std::move(t);
        Invalidate();
    }

    // 左侧图标（图标字体码位）。0 表示不画。
    void SetIcon(uint32_t glyph) {
        icon_ = glyph;
        Invalidate();
    }
    // 返回键（导航场景）。默认不显示。
    void SetShowBack(bool on) {
        showBack_ = on;
        Invalidate();
    }
    // 最大化态：中间那颗变成"还原"，图标也从单矩形变成双矩形。
    void SetMaximized(bool on) {
        if (maximized_ == on) return;
        maximized_ = on;
        Invalidate();
    }
    bool Maximized() const { return maximized_; }

    void SetOnButton(std::function<void(Button)> cb) { onButton_ = std::move(cb); }
    void SetOnBack(std::function<void()> cb) { onBack_ = std::move(cb); }

    // 某个系统按钮在控件坐标里的矩形（宿主做 WM_NCHITTEST 时要拿它排除）
    Rect ButtonRect(Button b) const;
    // 拖拽区：标题栏里除返回键和三个系统键以外的部分。宿主命中这里返回 HTCAPTION。
    bool IsDragArea(const Point& p) const;
    // 指针在哪个按钮上（自检与调试用）
    Button HotButton() const { return hot_; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    Rect DamageBounds(const Renderer& renderer) const override;

    bool Interactive() const override { return true; }
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerLeave() override;
    void OnActivate() override;

private:
    struct Slot {
        Button b = Button::None;
        Rect r;
    };
    void LayoutButtons();
    Button ButtonAt(const Point& p) const;
    void DrawGlyph(DrawList& dl, Button b, const Rect& box, const Color& c) const;

    std::wstring title_ = L"未命名窗口";
    std::wstring subtitle_;
    uint32_t icon_ = 0;
    bool showBack_ = false;
    bool maximized_ = false;

    Button hot_ = Button::None;
    Button pressed_ = Button::None;
    std::vector<Slot> slots_;

    std::function<void(Button)> onButton_;
    std::function<void()> onBack_;

    TextSpec spec_, subSpec_;
    Color fg_, subFg_, hoverBg_, pressBg_, closeHover_, closePress_, closeFg_;
    float h_ = 32.f;
    float btnW_ = 46.f;
    float iconSize_ = 16.f;
    float backW_ = 32.f;
    float glyphSize_ = 10.f;
    float padL_ = 8.f;
    std::wstring iconFile_;
};

// 把宿主窗口变成"自绘边框"：去掉系统标题栏和边框，客户区铺满整窗。
// 只做两件事——改窗口样式、处理 NCCALCSIZE；拖拽与命中测试由宿主拿 TitleBar 自己判。
class AppWindowTitleBar {
public:
    // hwnd 用 void* 传，公开头里不拖进 windows.h
    static bool ExtendIntoTitleBar(void* hwnd);
    // 去掉系统标题栏之后，窗口四周仍然要能拉伸：WM_NCCALCSIZE 里调它，
    // 会在客户区外留出 1px 的框。返回 true 表示已经处理，宿主直接 return 0。
    static bool HandleNcCalcSize(void* hwnd, int wParam, void* lParam, bool customFrame);
};

} // namespace xgui
