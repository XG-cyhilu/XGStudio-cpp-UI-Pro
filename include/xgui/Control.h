// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 控件基类：样式快照 + 状态位 + 高度过渡 + 布局约束 + 无障碍元数据。
// 设计语言包只通过 token 影响它，核心不含任何一套设计语言的具体值。

#pragma once

#include "xgui/Export.h"
#include "xgui/DrawList.h"
#include "xgui/Easing.h"
#include "xgui/Motion.h"
#include "xgui/Style.h"
#include "xgui/Theme.h"
#include "xgui/Types.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class Renderer;

// 状态位可以同时成立（例如 Focused + Pressed）。
enum class ControlState : uint32_t {
    None = 0,
    Hovered = 1u << 0,
    Pressed = 1u << 1,
    Focused = 1u << 2,
    Disabled = 1u << 3,
    Checked = 1u << 4,
    Selected = 1u << 5,
    Expanded = 1u << 6,
    Dragging = 1u << 7,
    Invalid = 1u << 8,
};

inline uint32_t operator|(ControlState a, ControlState b) {
    return (uint32_t)a | (uint32_t)b;
}

// 状态 → 高度。全部由使用者填写，核心不预设任何档位。
// 取值优先级：Disabled > Pressed > Hovered > Focused > rest。
struct ElevationMap {
    float rest = 0.f;
    float hovered = 0.f;
    float pressed = 0.f;
    float focused = 0.f;
    float disabled = 0.f;

    float For(uint32_t stateBits) const;
};

// 无障碍元数据进核心，UIA 服务端以后再接。
struct A11yInfo {
    std::string role;          // button / checkbox / listitem …
    std::string name;
    std::string description;
    std::string value;
    uint32_t states = 0;       // ControlState 位
    Rect rect;
    bool liveRegion = false;   // Toast / Message bar
    bool modal = false;        // Dialog / Drawer
};

class Control {
public:
    explicit Control(const char* name);
    virtual ~Control();

    Control(const Control&) = delete;
    Control& operator=(const Control&) = delete;

    const std::string& Name() const { return name_; }

    // 变体后缀：Button + "primary" → 前缀 "button.primary"
    void SetVariant(const char* v);
    const std::string& Variant() const { return variant_; }
    std::string Prefix() const;

    // ---- 主题 ----
    void AttachTheme(Theme* theme);
    Theme* GetTheme() const { return theme_; }
    // 懒构建：主题版本变过才重建，并回调一次 OnStyleChanged。
    const StyleSnapshot& Style();
    void InvalidateStyle();

    // ---- 状态 ----
    uint32_t State() const { return state_; }
    bool HasState(ControlState s) const { return (state_ & (uint32_t)s) != 0; }
    void SetState(uint32_t bits);
    void SetStateBit(ControlState s, bool on);

    // 禁用：不吃指针、不吃键盘激活。视觉降级由各控件自己挑颜色，
    // 这里只给判定，免得每个控件各写一遍 HasState(Disabled)。
    bool Disabled() const { return HasState(ControlState::Disabled); }
    // 能不能接指针：可交互且没被禁用。宿主命中时用它过滤，
    // 比每个控件在自己的 OnPointerDown 里各写一行靠谱。
    bool AcceptsPointer() const { return Interactive() && !Disabled(); }

    // 焦点框只在键盘导航（Tab）时出现。鼠标点进来不该糊一圈黑框 —— 这是 Fluent 的输入模态规则。
    void SetFocusVisible(bool on) { focusVisible_ = on; }
    bool FocusVisible() const { return focusVisible_; }

    // 脏区通知：状态/内容变了就喊一声，宿主收到后自己合并重绘。
    // 组件之间互相改状态（比如 Radio 组内互斥）时，光重绘"当前那个"是漏的。
    using DirtyHook = std::function<void(Control*)>;
    static void SetDirtyHook(DirtyHook fn);
    void Invalidate();

    // ---- 高度 ----
    void SetElevation(const ElevationMap& m);
    const ElevationMap& Elevation() const { return elev_; }
    void SetElevationMotion(float ms);
    // 高度过渡的缓动。默认减速曲线（开头快、收尾稳），按下/松开才对味。
    void SetElevationEase(const CubicBezier& c) { ease_ = c; }
    const CubicBezier& ElevationEase() const { return ease_; }
    float ElevationMotion() const { return motionMs_; }
    float Level() const { return level_; }
    float LevelTarget() const { return target_; }
    // 返回这一帧是否动过（调用方据此决定要不要重绘）。
    bool TickAnimation(float dt);
    void SettleAnimation();

    // ---- 悬停/按下的连续量（0..1）----
    // 颜色不该硬切，Fluent 的 hover 是约 100ms 的淡入。控件在 Paint 里
    // 直接拿这两个值去 Blend()，不用自己写过渡字段。
    float HoverT() const { return hoverM_.Value(); }
    float PressT() const { return pressM_.Value(); }
    void SetHoverMotion(float ms) { hoverMs_ = (std::max)(0.f, ms); }
    void SetPressMotion(float ms) { pressMs_ = (std::max)(0.f, ms); }

    // ---- 布局 ----
    // renderer 允许为空（纯几何组件用不上），文本类组件要靠它量字。
    virtual Size Measure(const Size& available, Renderer* renderer) = 0;
    virtual void Arrange(const Rect& r) { rect_ = r; }
    const Rect& Bounds() const { return rect_; }
    // 命中范围。下拉/建议面板这类超出控件的部分要靠它，默认就是布局矩形。
    virtual Rect HitBounds() const { return rect_; }

    // 自己被祖先滚动容器往哪儿裁了（ScrollView 重写）。
    // Bounds 永远是"内容坐标"，滚动只发生在绘制期，所以浮层要按屏幕位置摆的时候
    // 必须把这条链上的偏移减掉，否则菜单会整体往下掉一个滚动量。
    virtual float ScrollOffset() const { return 0.f; }
    virtual float ScrollOffsetX() const { return 0.f; }
    Rect ScreenBounds() const {
        Rect r = rect_;
        for (const Control* p = Parent(); p; p = p->Parent()) {
            r.y -= p->ScrollOffset();
            r.x -= p->ScrollOffsetX();
        }
        return r;
    }

    // 非高度类动画（骨架屏呼吸、Spinner 旋转）：返回 true 表示这一帧需要重绘。
    virtual bool Tick(float dt) { (void)dt; return false; }

    // 脏区：默认就是布局矩形。带阴影的控件必须重写，加上 Renderer::ShadowPad。
    virtual Rect DamageBounds(const Renderer& renderer) const;

    // ---- 绘制 ----
    virtual void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) = 0;

    // 焦点环：只在"键盘请进来的焦点"上画（Fluent 的输入模态规则），
    // 贴边外扩 2、2px 单环。颜色由调用方按 token 给，基类不掺设计语言值。
    void DrawFocusRing(DrawList& dl, float radius, const Color& color) const;

    // ---- 交互 ----
    // 参与命中测试的控件返回 true；纯展示组件（Text/Divider）保持 false。
    virtual bool Interactive() const { return false; }
    // 展开中的内联面板（建议列表这类非 PopupHost 浮层）。返回 true 时宿主应该
    // 把它排到最后再画一遍，否则按 Add 顺序画就会被后面的兄弟控件压穿。
    virtual bool WantsOverlay() const { return false; }
    // 光标：0 箭头 / 1 手型 / 2 文本插入
    virtual int CursorKind() const { return 0; }
    virtual void OnPointerDown(const Point&) {}
    virtual void OnPointerUp(const Point&) {}
    virtual void OnPointerMove(const Point&) {}
    // 指针离开控件（宿主在 hover 换人或 WM_MOUSELEAVE 时发一次）。
    // 容器要靠它收回滚动条的悬停态，光靠 Move 收不到"出去了"。
    virtual void OnPointerLeave() {}
    // 滚轮：delta 按"格"计，正数向上。吃掉返回 true。
    virtual bool OnWheel(const Point&, float) { return false; }
    virtual void OnKeyDown(int) {}
    virtual void OnChar(wchar_t) {}
    // 点击、空格、回车触发的激活
    virtual void OnActivate() {}

    // ---- 样式回调 ----
    // 主题版本变化后调用一次：在这里把 token 解析进自己的 POD 字段，帧内不再查表。
    virtual void OnStyleChanged() {}

    // ---- 无障碍 ----
    A11yInfo& A11y() { return a11y_; }
    const A11yInfo& A11y() const { return a11y_; }

    // ---- 树 ----
    void AddChild(Control* child);
    void RemoveChild(Control* child);
    Control* Parent() const { return parent_; }
    const std::vector<Control*>& Children() const { return children_; }
    int TabIndex = 0;   // 显式焦点顺序，不靠坐标推算

protected:
    void RecomputeTarget();

    Rect rect_;
    ElevationMap elev_;
    float motionMs_ = 0.f;

private:
    static DirtyHook dirtyHook_;
    std::string name_;
    std::string variant_;
    Theme* theme_ = nullptr;
    uint32_t styleVersion_ = 0;
    StyleSnapshot style_;
    uint32_t state_ = 0;
    bool focusVisible_ = true;
    float level_ = 0.f;
    float target_ = 0.f;
    // 过渡的起点与已用时：曲线不能被逐步累加，必须记住起点
    float animFrom_ = 0.f;
    float animElapsed_ = 0.f;
    CubicBezier ease_ = curves::decelerateMid;
    // 悬停/按下淡入淡出
    Motion hoverM_;
    Motion pressM_;
    // 150ms 才看得出"淡"，100ms 基本等于硬切；按下比悬停略短，手感才跟手
    float hoverMs_ = 150.f;
    float pressMs_ = 90.f;
    A11yInfo a11y_;
    Control* parent_ = nullptr;
    std::vector<Control*> children_;
};

} // namespace xgui
