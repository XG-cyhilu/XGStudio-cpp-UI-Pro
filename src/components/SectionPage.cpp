// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/SectionPage.h"

#include "xgui/Renderer.h"
#include "xgui/components/Text.h"
#include "xgui/components/VirtualStack.h"

#include <algorithm>

namespace xgui {

namespace {

// item 是"标题 + 说明 + 一整块内容"的新树，主题得递归挂到底，
// 否则内容里的按钮、复选框全是默认黑块。
void AttachDeep(Control* c, Theme* t) {
    if (!c) return;
    c->AttachTheme(t);
    for (Control* k : c->Children()) AttachDeep(k, t);
}

// 一节的外壳：标题、说明、内容三段竖排。标题与说明由它自己画，
// 内容是一棵外部给的控件树，尺寸全由 Block 决定，内容只负责自量。
class SectionBlock : public Control {
public:
    SectionBlock() : Control("sectionblock") {
        A11y().role = "group";

        title_ = new Text();
        TextSpec ts = title_->Spec();
        ts.size = 12.f;
        ts.weight = 600;
        title_->SetSpec(ts);
        AddChild(title_);

        note_ = new Text();
        note_->SetSecondary(true);
        AddChild(note_);
    }

    ~SectionBlock() override {
        ClearBody();
        RemoveChild(title_);
        delete title_;
        RemoveChild(note_);
        delete note_;
    }

    void Bind(const SectionPage::Entry* s) {
        sec_ = s;
        hasTitle_ = s && !s->title.empty();
        hasNote_ = s && !s->note.empty();
        if (hasTitle_) title_->SetText(s->title.c_str());
        if (hasNote_) note_->SetText(s->note.c_str());
        BuildBody();
    }

    Size Measure(const Size& available, Renderer* renderer) override {
        const float w = (std::max)(0.f, available.w);
        titleH_ = hasTitle_ ? title_->Measure(Size{ w, 1e6f }, renderer).h : 0.f;
        noteH_ = hasNote_ ? note_->Measure(Size{ w, 1e6f }, renderer).h : 0.f;
        bodyH_ = body_ ? body_->Measure(Size{ w, 1e6f }, renderer).h : 0.f;

        float h = 0.f;
        if (hasTitle_) h += titleH_ + 4.f;
        if (hasNote_) h += noteH_ + 2.f;
        if (body_) h += bodyH_ + 6.f;
        return Size{ w, h };
    }

    void Arrange(const Rect& r) override {
        rect_ = r;
        float y = r.y;
        if (hasTitle_) {
            title_->Arrange(Rect(r.x, y, r.w, titleH_));
            y += titleH_ + 4.f;
        }
        if (hasNote_) {
            note_->Arrange(Rect(r.x, y, r.w, noteH_));
            y += noteH_ + 2.f;
        }
        if (body_) {
            y += 4.f;
            body_->Arrange(Rect(r.x, y, r.w, bodyH_));
        }
    }

    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override {
        (void)style;
        if (rect_.Empty()) return;
        if (hasTitle_ && !title_->Bounds().Empty()) title_->Paint(renderer, dl, title_->Style());
        if (hasNote_ && !note_->Bounds().Empty()) note_->Paint(renderer, dl, note_->Style());
        if (body_ && !body_->Bounds().Empty()) body_->Paint(renderer, dl, body_->Style());
    }

    Rect DamageBounds(const Renderer& renderer) const override {
        Rect r = rect_;
        if (hasTitle_) r = r.Union(title_->DamageBounds(renderer));
        if (hasNote_) r = r.Union(note_->DamageBounds(renderer));
        if (body_) r = r.Union(body_->DamageBounds(renderer));
        return r;
    }

    bool Tick(float dt) override {
        bool moved = false;
        if (body_) {
            if (body_->TickAnimation(dt)) moved = true;
            if (body_->Tick(dt)) moved = true;
        }
        return moved;
    }

    void OnPointerDown(const Point& p) override {
        if (body_ && body_->HitBounds().Contains(p)) {
            pressedBody_ = body_;
            body_->SetStateBit(ControlState::Pressed, true);
            body_->OnPointerDown(p);
        }
    }

    void OnPointerMove(const Point& p) override {
        if (!body_) return;
        const bool in = body_->HitBounds().Contains(p);
        if (in != bodyHover_) {
            bodyHover_ = in;
            body_->SetStateBit(ControlState::Hovered, in);
            if (!in) body_->OnPointerLeave();
        }
        if (in) body_->OnPointerMove(p);
    }

    void OnPointerUp(const Point& p) override {
        Control* c = pressedBody_;
        pressedBody_ = nullptr;
        if (!c) return;
        c->SetStateBit(ControlState::Pressed, false);
        c->OnPointerUp(p);
        if (c->HitBounds().Contains(p)) c->OnActivate();
    }

    void OnPointerLeave() override {
        if (body_) {
            body_->SetStateBit(ControlState::Hovered, false);
            body_->SetStateBit(ControlState::Pressed, false);
            body_->OnPointerLeave();
        }
        bodyHover_ = false;
        pressedBody_ = nullptr;
    }

    bool OnWheel(const Point& p, float delta) override {
        if (body_ && body_->HitBounds().Contains(p)) return body_->OnWheel(p, delta);
        return false;
    }

private:
    void ClearBody() {
        if (!body_) return;
        RemoveChild(body_);
        delete body_;
        body_ = nullptr;
        bodyHover_ = false;
        pressedBody_ = nullptr;
    }

    void BuildBody() {
        ClearBody();
        if (!sec_ || !sec_->build) return;
        body_ = sec_->build();
        if (!body_) return;
        AddChild(body_);
        // 池里捞出来的壳已经带主题了，VirtualStack 不会再 AttachDeep，这里补上
        if (Theme* t = GetTheme()) AttachDeep(body_, t);
    }

    const SectionPage::Entry* sec_ = nullptr;
    Text* title_ = nullptr;
    Text* note_ = nullptr;
    Control* body_ = nullptr;

    bool hasTitle_ = false;
    bool hasNote_ = false;
    float titleH_ = 0.f;
    float noteH_ = 0.f;
    float bodyH_ = 0.f;

    bool bodyHover_ = false;
    Control* pressedBody_ = nullptr;
};

} // namespace

SectionPage::SectionPage() : ScrollView() {
    stack_ = new VirtualStack();
    stack_->SetGap(gap_);
    SetContent(stack_);
}

SectionPage::~SectionPage() = default;

void SectionPage::SetGap(float g) {
    gap_ = g;
    if (stack_) stack_->SetGap(g);
}

void SectionPage::SetSections(std::vector<Entry> secs) {
    // 先把实例全部作废：Block 里存着指向 sections_ 的指针，
    // 先清场再换数组，才不会有指向旧 vector 的残留。
    if (stack_) stack_->SetItemCount(0);
    sections_ = std::move(secs);
    if (!stack_) return;

    // 构造时 SetContent 拿到的主题还是空的；页面被挂上主题后（通常由宿主 Add 完再 SetSections）
    // 得把它转给内部列表，否则 item 全是没有主题的黑块。
    if (Theme* t = GetTheme()) stack_->AttachTheme(t);

    stack_->SetGap(gap_);
    stack_->SetItemCount((int)sections_.size());
    stack_->SetCreator([](int) { return new SectionBlock(); });
    stack_->SetKindProvider([](int) { return 0; });
    stack_->SetBinder([this](int i, Control* c) {
        if (i < 0 || i >= (int)sections_.size()) return;
        static_cast<SectionBlock*>(c)->Bind(&sections_[(size_t)i]);
    });
    // 没实测前按每节自己的估值算滚动条长度；进场后 VirtualStack 会用实测高回填
    stack_->SetHeightProvider([this](int i, float) {
        return i >= 0 && i < (int)sections_.size() ? sections_[(size_t)i].estimate : 0.f;
    });
    stack_->SetEstimate(120.f);

    // 宿主通常先 Arrange 再 SetSections，那一次内容高还是 0，列表被摆成了零高。
    // 这里按真实节数重新量一次、重新摆一次，滚动条与视口才算得对。
    if (!rect_.Empty()) {
        stack_->Measure(Size{ rect_.w, 1e6f }, nullptr);
        const float ch = stack_->ContentHeight();
        stack_->Arrange(Rect(rect_.x, rect_.y, rect_.w, ch));
        SetContentHeight(ch);
    }
    Invalidate();
}

int SectionPage::LiveCount() const { return stack_ ? stack_->LiveCount() : 0; }
int SectionPage::FirstVisible() const { return stack_ ? stack_->FirstVisible() : 0; }
int SectionPage::LastVisible() const { return stack_ ? stack_->LastVisible() : 0; }

void SectionPage::ScrollToSection(int index) {
    if (stack_) stack_->ScrollToIndex(index);
}

} // namespace xgui


