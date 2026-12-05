// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 浮层地基：菜单 / 下拉 / 提示 / 对话框共用。
// Popup 只负责"贴哪、多大、什么时候关"，卡片内容由子类 Paint。
// PopupHost 是进程内唯一的一份栈，宿主在绘制/鼠标/键盘三处各接一次就行。

#pragma once

#include "xgui/Control.h"
#include "xgui/Easing.h"

#include <functional>
#include <vector>

namespace xgui {

class PopupHost;

class Popup : public Control {
    friend class PopupHost;   // 栈要读写 open_ / onClosed_
public:
    explicit Popup(const char* name);
    ~Popup() override;

    // 锚点：贴在这个矩形外侧。留空则按客户区居中（对话框走这条）。
    void SetAnchor(const Rect& r) { anchor_ = r; }
    const Rect& Anchor() const { return anchor_; }

    // 优先方向：0 下 / 1 上 / 2 右 / 3 左。放不下时自动翻到对侧。
    void SetPlacement(int dir) { placement_ = dir; }
    // 进场方式。菜单是一整块从锚点那侧滑进来；下拉框的列表则要从横中线
    // 向上向下同时展开，两种手感完全不同，不能共用一套。
    enum class EnterStyle { Slide, ExpandVertical };
    void SetEnterStyle(EnterStyle s) { enter_ = s; }
    void SetGap(float g) { gap_ = g; }
    void SetFlip(bool f) { flip_ = f; }
    // 上下摆放时是否以锚点水平中线对齐（ToolTip 要居中，菜单要左对齐）
    void SetCenterOnAnchor(bool c) { centerX_ = c; }
    // 覆盖式下拉（Fluent ComboBox）：顶部与锚点顶部齐平，列表直接盖住控件本体，
    // 而不是挂在下方多出一截
    void SetCoverAnchor(bool c) { coverTop_ = c; }
    // 覆盖式下拉的额外竖直偏移：让"当前选中那一行"正好压在控件上
    void SetAnchorBiasY(float dy) { biasY_ = dy; }
    // 宽度跟锚点对齐：下拉框、菜单都要
    void SetMatchAnchorWidth(bool m) { matchWidth_ = m; }
    // 内容高度上限（还没有滚动容器，先夹住）
    void SetMaxHeight(float h) { maxH_ = h; }

    // 模态：铺遮罩、挡掉下层交互、焦点不许跑出去
    void SetModal(bool m) { modal_ = m; }
    bool Modal() const { return modal_; }
    void SetDismissOnOutside(bool d) { dismissOutside_ = d; }
    void SetDismissOnEsc(bool d) { dismissOnEsc_ = d; }
    void SetOnClosed(std::function<void()> cb) { onClosed_ = std::move(cb); }
    // 谁打开的：点回自己身上不算"点外面"
    void SetOwner(Control* c) { owner_ = c; }
    Control* Owner() const { return owner_; }

    bool Open();
    void Close();
    bool IsOpen() const { return open_; }
    // 正在播退场动画：逻辑上已经关了，但还留在栈上把最后几帧画完
    bool Closing() const { return closing_; }

    // 进场/退场进度 0..1：宿主拿它做淡入淡出 + 沿锚点方向的缩放
    float AnimT() const { return closing_ ? closeM_.Value() : openM_.Value(); }
    bool Tick(float dt) override;

    // 浮层的尺寸由 MeasurePopup 定；Measure 只是满足基类接口
    Size Measure(const Size& available, Renderer*) override {
        (void)available;
        return Size{ rect_.w, rect_.h };
    }
    // 内容尺寸（host 量完再定位）
    virtual Size MeasurePopup(Renderer* r, const Rect& client) {
        return Measure(Size{ client.w, client.h }, r);
    }
    // 遮罩色，默认没有
    virtual Color Scrim() const { return Color::Transparent(); }

    bool Interactive() const override { return true; }
    Rect HitBounds() const override { return rect_; }

    // 键盘：返回 true 表示这个键被浮层吃掉了
    virtual bool PopupKey(int vk) { (void)vk; return false; }
    virtual bool PopupChar(wchar_t) { return false; }

    const Rect& ClientRect() const { return client_; }

    // 材质：浮层是 Acrylic 最典型的用武之地（磨砂玻璃、透出底下的内容）。
    // 设了就由 PaintCard 负责垫底，卡片自己的底色要让位，否则材质白做。
    void SetMaterial(uint32_t m) { material_ = m; }
    uint32_t MaterialHandle() const { return material_; }

    // 投影垂直偏移：正值把整片投影往下推，上沿因此不留影、下沿更重。
    // 10~20 之间是这份规范里浮层的舒适区，菜单取 12、对话框取 16。
    void SetShadowOffset(float v) { shadowOffset_ = v; }

    // 进出场时序。默认按 flyout 的 180/100ms 走；下拉这种"就地展开"的要更短，
    // 否则和鼠标点击的节奏对不上，显得拖泥带水。
    void SetTiming(float openSec, float closeSec,
                   CubicBezier openCurve = curves::decelerateMin,
                   CubicBezier closeCurve = curves::accelerateMid) {
        openSeconds_ = openSec;
        closeSeconds_ = closeSec;
        openCurve_ = openCurve;
        closeCurve_ = closeCurve;
    }

protected:
    // 子类的 style 可能在 OnStyleChanged 里重算尺寸，host 会在 Layout 前重建一次样式
    void PlaceTo(const Rect& client, const Size& want);

    // 浮层卡片：投影 + 底 + 1px 描边。所有浮层的"脸"都从这里出，保证质感一致。
    // 投影是 5 层同心圆角叠出来的，不依赖 D2D 阴影效果（远程桌面/无硬件加速也稳）。
    void PaintCard(DrawList& dl, const Rect& r, float radius, const Color& bg,
                   const Color& stroke) const;

    // Fluent 2 的浮层投影很收：light-dismiss 那种灰雾一大就显脏
    float shadowSpread_ = 10.f;
    float shadowAlpha_ = 0.11f;
    float shadowOffset_ = 12.f;
    uint32_t material_ = 0xFFFFFFFFu;

    float openSeconds_ = 0.18f;
    float closeSeconds_ = 0.10f;
    CubicBezier openCurve_ = curves::decelerateMin;
    CubicBezier closeCurve_ = curves::accelerateMid;

    Rect anchor_;
    int placement_ = 0;
    float gap_ = 4.f;
    bool flip_ = true;
    bool centerX_ = false;
    bool coverTop_ = false;
    float biasY_ = 0.f;
    bool matchWidth_ = false;
    float maxH_ = 0.f;
    bool modal_ = false;
    bool dismissOutside_ = true;
    bool dismissOnEsc_ = true;
    bool open_ = false;
    bool closing_ = false;
    EnterStyle enter_ = EnterStyle::Slide;
    // 进场用减速曲线（0→1），退场用加速曲线（1→0），时长短一截：
    // 关门比开门利索，这是 Fluent 的惯例，也是手感上该有的差别。
    Motion openM_;
    Motion closeM_;
    Rect client_;
    std::function<void()> onClosed_;
    Control* owner_ = nullptr;
};

// 浮层栈。宿主必须做三件事：Attach（喂渲染器和客户区）、Paint（最后画）、
// 把鼠标/键盘先递给它。其余全自动。
class PopupHost {
public:
    static PopupHost& Instance();
    friend class Popup;

    void Attach(Renderer* r, const Rect& client);
    // 浮层开/关/尺寸变化后宿主怎么重绘：一般整屏，遮罩一进一出必须整屏
    void SetInvalidateHook(std::function<void(const Rect&)> fn) { invalidate_ = std::move(fn); }

    void Open(Popup* p);
    void Close(Popup* p);
    // 逐个播退场动画地清场（滚动、切页这类"整批收起"用这个）
    void CloseAllAnimated();
    // 只摘栈不回调：Popup 析构时用，避免回调碰到已析构的对象
    void Detach(Popup* p);
    void CloseAll();
    void Relayout();
    Rect Relayout(Popup* p);   // 只重排一个，返回它的旧脏区

    // "没有活动浮层"：正在播退场动画的不算，否则收起的 100ms 里宿主会以为还有浮层
    bool Empty() const { return Top() == nullptr; }
    int Count() const { return (int)stack_.size(); }
    Popup* Top() const;
    Popup* Find(const Point& p) const;
    // 有模态浮层时下层不许吃事件
    bool ModalBlocking() const;

    // 返回 true 表示这次输入被浮层消费（含"点外面顺手关掉"）
    // hitControl：这次点击在普通控件里命中了谁（没有就传空）。
    // 命中浮层的 owner 时不消费，让 owner 自己去 toggle。
    bool PointerDown(const Point& p, Control* hitControl);
    bool PointerUp(const Point& p);
    bool PointerMove(const Point& p);
    // 滚轮：指针在浮层里就交给它（菜单的滚动靠这个）
    bool Wheel(const Point& p, float delta);
    bool Key(int vk);
    bool Char(wchar_t ch);

    void Paint(Renderer& r, DrawList& dl);
    Rect Damage() const;
    // 浮层进场动画推进；返回 true 表示这一帧需要重绘浮层区域
    bool Tick(float dt);

private:
    std::vector<Popup*> stack_;
    // 本帧被摘掉的浮层留下的旧区域。Tick 之后马上有人调 Damage() 要重绘，
    // 那时对象已经出栈了，不在这儿记一笔就会留下最后一帧的残影。
    Rect lastTickDamage_;
    Renderer* r_ = nullptr;
    Rect client_;
    std::function<void(const Rect&)> invalidate_;
};

} // namespace xgui
