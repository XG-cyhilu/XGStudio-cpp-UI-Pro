// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/Popup.h"

#include "xgui/Renderer.h"

#include <algorithm>
#include <cmath>

namespace xgui {

// ---------------------------------------------------------------- Popup

Popup::Popup(const char* name) : Control(name) {
    SetElevationMotion(0.f);
}

Popup::~Popup() {
    if (open_) PopupHost::Instance().Detach(this);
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
            float below = client.B() - (anchor_.B() + gap_);
            float above = anchor_.y - client.y - gap_;
            float right = client.R() - (anchor_.R() + gap_);
            float left = anchor_.x - client.x - gap_;
            if (dir == 0 && h > below && above > below) dir = 1;
            else if (dir == 1 && h > above && below > above) dir = 0;
            else if (dir == 2 && w > right && left > right) dir = 3;
            else if (dir == 3 && w > left && right > left) dir = 2;
        }

        switch (dir) {
        case 0: x = anchor_.x; y = anchor_.B() + gap_; break;
        case 1: x = anchor_.x; y = anchor_.y - gap_ - h; break;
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
    // 外淡内浓：i 越大越靠外。中心部分最后被卡片自己盖掉，只留边缘的柔光。
    // 8 层、步长按 t^1.4 分布，边缘才不会出现台阶。
    const int kLayers = 8;
    for (int i = kLayers; i >= 1; --i) {
        float t = (float)i / (float)kLayers;
        float grow = shadowSpread_ * std::pow(t, 1.4f);
        float a = shadowAlpha_ * std::pow(1.f - t, 1.2f) + 0.006f;
        dl.FillRound(Rect(r.x - grow, r.y - grow + shadowOffset_, r.w + grow * 2.f, r.h + grow * 2.f),
                     radius + grow, Color::Black(a));
    }
    dl.FillRound(r, radius, bg);
    if (stroke.a > 0.f) dl.StrokeRound(r.Inflate(-0.5f), radius, 1.f, stroke);
}

bool Popup::Open() {
    if (open_) return true;
    return PopupHost::Instance().Open(this);
}

void Popup::Close() {
    if (!open_) return;
    PopupHost::Instance().Close(this);
}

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

bool PopupHost::Open(Popup* p) {
    if (!p) return false;
    for (Popup* q : stack_) {
        if (q == p) return true;
    }
    if (!r_) return false;

    // 浮层自己没主题时从 owner 继承：否则 Style() 拿到空快照，颜色全是未初始化
    if (!p->GetTheme() && p->Owner() && p->Owner()->GetTheme()) {
        p->AttachTheme(p->Owner()->GetTheme());
    }

    stack_.push_back(p);
    // 开关状态直接压在控件上，子类 Paint 读它决定箭头方向之类
    p->open_ = true;
    Relayout(p);
    if (invalidate_) {
        Rect d = p->Bounds().Inflate(40.f);
        if (p->Modal() || p->Scrim().a > 0.f) d = d.Union(client_);   // 遮罩是整屏的
        invalidate_(d);
    }
    return true;
}

void PopupHost::Close(Popup* p) {
    for (size_t i = 0; i < stack_.size(); ++i) {
        if (stack_[i] != p) continue;
        Rect old = p->Bounds().Inflate(40.f);
        if (p->Modal()) old = old.Union(client_);
        stack_.erase(stack_.begin() + static_cast<std::ptrdiff_t>(i));
        p->open_ = false;
        if (p->onClosed_) p->onClosed_();
        if (invalidate_) invalidate_(old);
        return;
    }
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
    return stack_.empty() ? nullptr : stack_.back();
}

Popup* PopupHost::Find(const Point& p) const {
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if ((*it)->Bounds().Contains(p)) return *it;
    }
    return nullptr;
}

bool PopupHost::ModalBlocking() const {
    for (Popup* p : stack_) {
        if (p->Modal()) return true;
    }
    return false;
}

bool PopupHost::PointerDown(const Point& p, Control* hitControl) {
    if (stack_.empty()) return false;

    Popup* hit = Find(p);
    if (hit) {
        // 只有最顶层吃输入；被盖住的下层浮层当不存在
        if (hit != stack_.back()) return true;
        hit->OnPointerDown(p);
        return true;
    }

    // 点回打开自己的那个控件：交给它 toggle，别当成"点外面"
    if (hitControl && stack_.back()->Owner() == hitControl) return false;

    // 点在浮层外面：只关最上面那一层（WinUI 的层级语义），且它允许外点关闭
    Popup* top = stack_.back();
    if (top->dismissOutside_) {
        Close(top);
    }
    // 不管关没关，这次点击都不往下传：否则点"外面"的同时会顺手点到下面的按钮
    return true;
}

bool PopupHost::PointerUp(const Point& p) {
    if (stack_.empty()) return false;
    Popup* top = stack_.back();
    if (top->Bounds().Contains(p)) top->OnPointerUp(p);
    return true;
}

bool PopupHost::PointerMove(const Point& p) {
    if (stack_.empty()) return false;
    Popup* top = stack_.back();
    top->OnPointerMove(p);
    return top->Bounds().Contains(p);
}

bool PopupHost::Key(int vk) {
    if (stack_.empty()) return false;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if ((*it)->PopupKey(vk)) return true;
    }
    // Esc 兜底：没人认领就关最上面一层
    if (vk == 0x1B) {
        Popup* top = stack_.back();
        if (top->dismissOnEsc_) {
            Close(top);
            return true;
        }
    }
    return true;   // 有浮层时键盘不外泄
}

bool PopupHost::Char(wchar_t ch) {
    if (stack_.empty()) return false;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if ((*it)->PopupChar(ch)) return true;
    }
    return true;
}

void PopupHost::Paint(Renderer& r, DrawList& dl) {
    if (stack_.empty()) return;
    for (Popup* p : stack_) {
        Color scrim = p->Scrim();
        if (scrim.a > 0.f) dl.FillRect(client_, scrim);
    }
    for (Popup* p : stack_) {
        p->Paint(r, dl, p->Style());
    }
}

Rect PopupHost::Damage() const {
    if (stack_.empty()) return Rect();
    Rect d;
    for (Popup* p : stack_) {
        d = d.Union(p->Bounds().Inflate(40.f));
        if (p->Modal() || p->Scrim().a > 0.f) d = d.Union(client_);
    }
    return d;
}

} // namespace xgui
