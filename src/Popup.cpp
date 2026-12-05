// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Popup.h"

#include "xgui/Renderer.h"

#include <algorithm>
#include <cmath>

namespace xgui {

namespace {
// 进出场时长现在挂在 Popup 上（Popup::SetTiming），这里只留滑入距离。
// 滑入距离。Fluent 的浮层就是从上沿滑出十来像素，再多就成抽屉了。
constexpr float kSlideDip = 10.f;
}

// ---------------------------------------------------------------- Popup

Popup::Popup(const char* name) : Control(name) {
    SetElevationMotion(0.f);
}

Popup::~Popup() {
    // 无条件摘栈：正在播退场动画时 open_ 已经是 false 了，但对象仍然在栈上，
    // 只按 open_ 判断会让栈里留下指针。Detach 找不到自己会直接返回。
    PopupHost::Instance().Detach(this);
}

void Popup::PlaceTo(const Rect& client, const Size& want) {
    client_ = client;
    float w = want.w;
    float h = want.h;
    if (maxH_ > 0.f && h > maxH_) h = maxH_;

    float x = client.x;
    float y = client.y;

    if (anchor_.Empty()) {
        // 没有锚点：居中（对话框）
        x = client.x + (client.w - w) * 0.5f;
        y = client.y + (client.h - h) * 0.5f;
    } else {
        if (matchWidth_) w = anchor_.w;
        int dir = placement_;

        // 放不下就翻到对侧：先看够不够，再比两侧谁更宽裕
        if (flip_) {
            // 覆盖式下拉的可视空间从锚点顶部算起（列表要把控件本身盖住）
            const float downEdge = coverTop_ ? anchor_.y : anchor_.B() + gap_;
            float below = client.B() - downEdge;
            float above = anchor_.y - client.y - gap_;
            float right = client.R() - (anchor_.R() + gap_);
            float left = anchor_.x - client.x - gap_;
            if (dir == 0 && h > below && above > below) dir = 1;
            else if (dir == 1 && h > above && below > above) dir = 0;
            else if (dir == 2 && w > right && left > right) dir = 3;
            else if (dir == 3 && w > left && right > left) dir = 2;
        }

        const float cx = anchor_.x + anchor_.w * 0.5f;
        const float ax = centerX_ ? (cx - w * 0.5f) : anchor_.x;
        switch (dir) {
        case 0: x = ax; y = (coverTop_ ? anchor_.y : anchor_.B() + gap_) + biasY_; break;
        case 1: x = ax; y = (coverTop_ ? (anchor_.B() - h) : (anchor_.y - gap_ - h)) + biasY_; break;
        case 2: x = anchor_.R() + gap_; y = anchor_.y; break;
        default: x = anchor_.x - gap_ - w; y = anchor_.y; break;
        }
    }

    const float m = 8.f;
    x = Clampf(x, client.x + m, (std::max)(client.x + m, client.R() - w - m));
    y = Clampf(y, client.y + m, (std::max)(client.y + m, client.B() - h - m));
    Arrange(Rect(x, y, w, h));
}

void Popup::PaintCard(DrawList& dl, const Rect& r, float radius, const Color& bg,
                      const Color& stroke) const {
    // 分层近似高斯投影。这里有两条硬约束：
    //  1) 8 位 alpha 的量化步长是 1/255≈0.004。单层 alpha 低于这个量级会被直接舍入成 0，
    //     层数堆再多也等于没画（之前 24 层就是这么消失的）。
    //  2) 层与层之间的 grow 步进要小于 1.5px，否则边缘会看出同心台阶。
    // 于是取 12 层 × 每层 ~5/255，环带累计约 18%，既够浓又够匀。
    const int kLayers = 12;
    for (int i = kLayers; i >= 1; --i) {
        float t = (float)i / (float)kLayers;                     // 1 = 最外圈
        float grow = shadowSpread_ * std::pow(t, 1.35f);
        float a = (shadowAlpha_ / 9.f) * (0.55f + 0.45f * t);
        dl.FillRound(Rect(r.x - grow, r.y - grow + shadowOffset_, r.w + grow * 2.f, r.h + grow * 2.f),
                     radius + grow * 0.85f, Color::Black(a));
    }
    // 材质优先：Acrylic 自己就是一层"半透明的脸"，再盖一层不透明底色等于白做。
    // 只留一档极薄的 veil 压住极端底色，保证文字对比度。
    if (material_ != 0xFFFFFFFFu) {
        dl.Backdrop(r, radius, material_);
        if (bg.a > 0.f) dl.FillRound(r, radius, bg.WithAlpha(bg.a * 0.12f));
    } else {
        dl.FillRound(r, radius, bg);
    }
    if (stroke.a > 0.f) dl.StrokeRound(r, radius, 1.f, stroke);
}

bool Popup::Open() {
    if (open_) return true;
    PopupHost::Instance().Open(this);
    return open_;
}

void Popup::Close() {
    if (!open_) return;
    PopupHost::Instance().Close(this);
}

bool Popup::Tick(float dt) { return openM_.Tick(dt); }

// ---------------------------------------------------------------- PopupHost

PopupHost& PopupHost::Instance() {
    static PopupHost host;
    return host;
}

void PopupHost::Attach(Renderer* r, const Rect& client) {
    r_ = r;
    const bool resized = (client.w != client_.w || client.h != client_.h ||
                          client.x != client_.x || client.y != client_.y);
    client_ = client;
    if (resized) Relayout();
}

void PopupHost::Open(Popup* p) {
    if (!p) return;
    for (Popup* q : stack_) {
        if (q != p) continue;
        if (p->closing_) {
            // 退场还没放完又要开：从当前可见度接回进场，不能从 0 重来，否则闪一下
            const float t = p->closeM_.Value();
            p->closing_ = false;
            p->open_ = true;
            p->openM_.Jump(t);
            p->openM_.Set(1.f, p->openSeconds_, p->openCurve_);
            Relayout(p);
            if (invalidate_) invalidate_(p->Bounds().Inflate(40.f));
        }
        return;
    }
    if (!r_) return;

    // 浮层自己没主题时从 owner 继承：否则 Style() 拿到空快照，颜色全是未初始化
    if (!p->GetTheme() && p->Owner() && p->Owner()->GetTheme()) {
        p->AttachTheme(p->Owner()->GetTheme());
    }

    stack_.push_back(p);
    // 开关状态直接压在控件上，子类 Paint 读它决定箭头方向之类
    p->open_ = true;
    p->openM_.Jump(0.f);
    p->openM_.Set(1.f, p->openSeconds_, p->openCurve_);
    Relayout(p);
    if (invalidate_) {
        Rect d = p->Bounds().Inflate(40.f);
        if (p->Modal() || p->Scrim().a > 0.f) d = d.Union(client_);   // 遮罩是整屏的
        invalidate_(d);
    }
}

// 开始退场。不摘栈——对象得留在栈上把最后 100ms 画完，动画结束才由 Tick 移除。
// 标记成 closing 的那一刻 open_ 就变 false：逻辑上已经关了，命中、键盘、子类的
// "展开中"判断全部按关着走，只有绘制还看得到它。
void PopupHost::Close(Popup* p) {
    if (!p || p->closing_ || !p->open_) return;
    Rect old = p->Bounds().Inflate(40.f);
    if (p->Modal() || p->Scrim().a > 0.f) old = old.Union(client_);
    p->closing_ = true;
    p->open_ = false;
    // 从当前可见度接着退，进场还没放完就被关掉也不会跳一下
    const float from = p->openM_.Value();
    p->closeM_.Jump(from);
    p->closeM_.Set(0.f, p->closeSeconds_, p->closeCurve_);
    if (invalidate_) invalidate_(old);
}

void PopupHost::CloseAllAnimated() {
    if (stack_.empty()) return;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) Close(*it);
    if (invalidate_) invalidate_(client_);
}

void PopupHost::Detach(Popup* p) {
    for (size_t i = 0; i < stack_.size(); ++i) {
        if (stack_[i] != p) continue;
        stack_.erase(stack_.begin() + static_cast<std::ptrdiff_t>(i));
        p->open_ = false;
        return;
    }
}

void PopupHost::CloseAll() {
    if (stack_.empty()) return;
    // 从顶往下关，里层的 onClosed 先收到
    while (!stack_.empty()) {
        Popup* p = stack_.back();
        stack_.pop_back();
        p->open_ = false;
        if (p->onClosed_) p->onClosed_();
    }
    if (invalidate_) invalidate_(client_);
}

void PopupHost::Relayout() {
    for (Popup* p : stack_) Relayout(p);
}

Rect PopupHost::Relayout(Popup* p) {
    if (!p || !r_) return Rect();
    Rect old = p->Bounds().Inflate(40.f);
    if (p->Modal() || p->Scrim().a > 0.f) old = old.Union(client_);
    p->InvalidateStyle();
    p->Style();   // 让 OnStyleChanged 先跑，尺寸可能变
    Size want = p->MeasurePopup(r_, client_);
    p->PlaceTo(client_, want);
    return old;
}

Popup* PopupHost::Top() const {
    // 正在退场的浮层已经"逻辑关闭"，不该再接输入
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if (!(*it)->closing_) return *it;
    }
    return nullptr;
}

Popup* PopupHost::Find(const Point& p) const {
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if ((*it)->closing_) continue;
        if ((*it)->Bounds().Contains(p)) return *it;
    }
    return nullptr;
}

bool PopupHost::ModalBlocking() const {
    for (Popup* p : stack_) {
        if (p->Modal() && !p->closing_) return true;
    }
    return false;
}

bool PopupHost::PointerDown(const Point& p, Control* hitControl) {
    Popup* top = Top();
    if (!top) return false;

    // 纯显示浮层（ToolTip：非模态 + 不响应"点外面关闭"）不参与命中拦截。
    // 否则鼠标停一会儿冒出提示后，对下面控件的第一次点击会被它悄悄吃掉，
    // 表现就是"带提示的按钮都得点两下"。
    if (!top->modal_ && !top->dismissOutside_) return false;

    Popup* hit = Find(p);
    if (hit) {
        // 只有最顶层吃输入；被盖住的下层浮层当不存在
        if (hit != top) return true;
        hit->OnPointerDown(p);
        return true;
    }

    // 点回打开自己的那个控件：等同于"再点一下收起"。这里必须由浮层自己关掉并吞掉这次点击，
    // 否则 down 关掉、up 又落到控件上触发 OnActivate 把浮层重新打开——表现就是闪一下又弹出来。
    if (hitControl && top->Owner() == hitControl) {
        if (top->dismissOutside_) Close(top);
        return true;
    }

    // 点在浮层外面：只关最上面那一层（WinUI 的层级语义），且它允许外点关闭
    if (top->dismissOutside_) Close(top);
    // 不管关没关，这次点击都不往下传：否则点"外面"的同时会顺手点到下面的按钮
    return true;
}

bool PopupHost::PointerUp(const Point& p) {
    Popup* top = Top();
    if (!top) return false;
    if (!top->modal_ && !top->dismissOutside_) return false;   // 纯显示浮层不吞抬起
    if (top->Bounds().Contains(p)) top->OnPointerUp(p);
    return true;
}

bool PopupHost::PointerMove(const Point& p) {
    Popup* top = Top();
    if (!top) return false;
    if (!top->modal_ && !top->dismissOutside_) return false;   // 鼠标动一下就该由页面决定关不关提示
    top->OnPointerMove(p);
    return top->Bounds().Contains(p);
}

bool PopupHost::Wheel(const Point& p, float delta) {
    Popup* top = Top();
    if (!top) return false;
    if (!top->rect_.Contains(p)) return false;
    return top->OnWheel(p, delta);
}

bool PopupHost::Key(int vk) {
    Popup* top = Top();
    if (!top) return false;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if ((*it)->closing_) continue;
        if ((*it)->PopupKey(vk)) return true;
    }
    // Esc 兜底：没人认领就关最上面一层
    if (vk == 0x1B && top->dismissOnEsc_) {
        Close(top);
        return true;
    }
    return true;   // 有浮层时键盘不外泄
}

bool PopupHost::Char(wchar_t ch) {
    if (!Top()) return false;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if ((*it)->closing_) continue;
        if ((*it)->PopupChar(ch)) return true;
    }
    return true;
}

void PopupHost::Paint(Renderer& r, DrawList& dl) {
    if (stack_.empty()) return;
    for (Popup* p : stack_) {
        Color scrim = p->Scrim();
        if (scrim.a > 0.f) dl.FillRect(client_, scrim.WithAlpha(scrim.a * p->AnimT()));
    }
    for (Popup* p : stack_) {
        const float t = p->AnimT();
        if (t >= 1.f) {
            p->Paint(r, dl, p->Style());
            continue;
        }
        // 进场两种：菜单整块从锚点那侧滑进来；下拉框的列表绕横中线上线同时展开。
        // 后者如果用滑动，列表就会从控件上沿往下铺，跟菜单混成一回事了。
        const Rect rc = p->rect_;
        if (p->enter_ == Popup::EnterStyle::ExpandVertical) {
            const float sy = 0.18f + 0.82f * t;
            dl.PushTransform(1.f, sy, Point(rc.CX(), rc.CY()));
        } else {
            const bool below = rc.CY() >= p->Anchor().CY();
            const float slide = kSlideDip * (1.f - t) * (below ? -1.f : 1.f);
            dl.PushTranslate(0.f, slide);
        }
        dl.PushLayer((std::min)(1.f, t * 1.6f));
        p->Paint(r, dl, p->Style());
        dl.PopLayer();
        dl.PopTransform();
    }
}

bool PopupHost::Tick(float dt) {
    bool moved = false;
    lastTickDamage_ = Rect();
    for (size_t i = 0; i < stack_.size();) {
        Popup* p = stack_[i];
        if (p->openM_.Tick(dt)) moved = true;
        if (p->closing_) {
            const bool anim = p->closeM_.Tick(dt);
            lastTickDamage_ = lastTickDamage_.Union(p->Bounds().Inflate(40.f));
            if (!anim) {
                // 退场放完了：这时才真正出栈、才回调。
                // onClosed 里可能 reset 掉 unique_ptr，所以回调之后不能再碰 p。
                Rect gone = p->Bounds().Inflate(40.f);
                if (p->Modal() || p->Scrim().a > 0.f) gone = gone.Union(client_);
                stack_.erase(stack_.begin() + static_cast<std::ptrdiff_t>(i));
                p->closing_ = false;
                if (p->onClosed_) p->onClosed_();
                lastTickDamage_ = lastTickDamage_.Union(gone);
                moved = true;
                continue;
            }
            moved = true;
        }
        ++i;
    }
    return moved;
}

Rect PopupHost::Damage() const {
    Rect d = lastTickDamage_;
    for (Popup* p : stack_) {
        d = d.Union(p->Bounds().Inflate(40.f));
        if (p->Modal() || p->Scrim().a > 0.f) d = d.Union(client_);
    }
    return d;
}

} // namespace xgui
