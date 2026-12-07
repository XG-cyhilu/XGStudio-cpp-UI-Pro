// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// WinUI 按钮家族的其余成员：ToggleButton / RepeatButton / DropDownButton /
// SplitButton / ToggleSplitButton。样式全覆盖在 button.* 上，差异只写自己的前缀。

#pragma once

#include "xgui/components/Button.h"

#include <functional>

namespace xgui {

// 可切换的按钮：Checked 时走 button.checked.*（缺了回落 button.*）
class ToggleButton : public Button {
public:
    ToggleButton();
    bool Toggled() const { return HasState(ControlState::Checked); }
    void SetToggled(bool on) { SetStateBit(ControlState::Checked, on); }
    void SetOnToggle(std::function<void(bool)> cb) { onToggle_ = std::move(cb); }
    void OnActivate() override;
    void OnStyleChanged() override;
    // 选中态配色在这里现切。放到 OnStyleChanged 里只对构建那一刻有效，
    // 运行时点一下 OnStyleChanged 根本不会再跑，颜色就一直停在旧的那套。
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;

private:
    std::function<void(bool)> onToggle_;
    Color bgRestChecked_, bgHoverChecked_, bgPressedChecked_;
    Color fgChecked_, strokeChecked_;
};

// 按住连发：先等一下，之后按间隔重复。适合 +/- 这类计数按钮。
class RepeatButton : public Button {
public:
    RepeatButton();
    void SetDelay(float ms) { delay_ = ms; }
    void SetInterval(float ms) { interval_ = ms; }
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    bool Tick(float dt) override;

private:
    float delay_ = 600.f;
    float interval_ = 60.f;
    float wait_ = 0.f;
    float acc_ = 0.f;
    bool armed_ = false;
};

// 文本 + 尾部下箭头。箭头点击语义由宿主决定（通常开菜单）。
class DropDownButton : public Button {
public:
    DropDownButton();
    void SetArrowGlyph(uint32_t cp) { arrow_ = cp; }
    // 菜单开合由宿主通知：箭头要跟着翻 180°，不然用户看不出"已经展开了"
    void SetExpanded(bool on);
    void OnStyleChanged() override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    bool Tick(float dt) override;

protected:
    // 箭头是画在内容之外的，得先把这块宽度从居中里扣掉
    float ContentInsetRight() const override { return arrow_ ? (arrowSize_ + arrowGap_) : 0.f; }

private:
    uint32_t arrow_ = 0;
    float arrowSize_ = 12.f;
    float arrowGap_ = 6.f;
    Motion openM_;      // 0 收起 → 1 展开，167ms decelerateMid
};

// 主段 + 下拉段。两段各自命中、各自回调。
class SplitButton : public Control {
public:
    SplitButton();
    void SetText(std::wstring t) { text_ = std::move(t); }
    void SetGlyph(uint32_t cp) { glyph_ = cp; }
    void SetArrowGlyph(uint32_t cp) { arrow_ = cp; }
    void SetOnPress(std::function<void()> cb) { onPress_ = std::move(cb); }
    void SetOnDrop(std::function<void()> cb) { onDrop_ = std::move(cb); }
    // 下拉段展开时箭头翻转（和 DropDownButton 一致）
    void SetExpanded(bool on);

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 1; }
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnActivate() override;
    bool Tick(float dt) override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

protected:
    void PaintParts(Renderer& renderer, DrawList& dl);
    Rect MainRect() const;
    Rect DropRect() const;
    virtual Color DropBgT(float hovT, float prsT) const;

    std::wstring text_;
    uint32_t glyph_ = 0, arrow_ = 0;
    TextSpec spec_;
    std::function<void()> onPress_, onDrop_;
    bool downInDrop_ = false;
    // 指针此刻停在下拉段还是主段：两段各自变色，不能整块一起亮
    bool hoverDrop_ = false;

    Color bgRest_, bgHover_, bgPressed_, bgDisabled_;
    Color bgDropRest_, bgDropHover_, bgDropPressed_;
    Color fg_, fgDisabled_, stroke_, strokeHover_, strokeDisabled_, focusRing_;
    float radius_ = 4.f, padH_ = 12.f, minH_ = 32.f, gap_ = 8.f, iconSize_ = 16.f;
    float dropW_ = 32.f, arrowSize_ = 12.f;
    Motion dropM_;   // 下拉段展开程度，箭头翻角用
    // 指针在主段和下拉段之间的横向"重心"：0 全在主段、1 全在下拉段。
    // 用它把整体的 HoverT 摊到两段上，指针挪过去时是交叉淡变，不是一块先灭一块再亮。
    Motion dropMix_;
    std::wstring iconFileRegular_, iconFileFilled_;
};

// SplitButton + 可切换：下拉段点击切换 Checked，勾/箭头互换
class ToggleSplitButton : public SplitButton {
public:
    ToggleSplitButton();
    bool Toggled() const { return HasState(ControlState::Checked); }
    void SetToggled(bool on) { SetStateBit(ControlState::Checked, on); }
    void SetCheckGlyph(uint32_t cp) { check_ = cp; }
    void SetOnToggle(std::function<void(bool)> cb) { onToggle_ = std::move(cb); }
    void OnActivate() override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;

protected:
    Color DropBgT(float hovT, float prsT) const override;

private:
    uint32_t check_ = 0;
    std::function<void(bool)> onToggle_;
};

} // namespace xgui
