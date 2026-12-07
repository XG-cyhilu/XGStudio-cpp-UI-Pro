// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Buttons.h"

#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

namespace {

// 读 token 时先查自己的前缀，再回落到 button.*，最后才是硬默认。
struct Lookup {
    const StyleSnapshot& s;
    const char* self;

    Color col(const char* suffix, const Color& fb) const {
        std::string bk = std::string("button.") + suffix;
        std::string mk = std::string(self) + "." + suffix;
        if (s.HasKey(mk)) return s.ColorOf(mk, fb);
        if (s.HasKey(bk)) return s.ColorOf(bk, fb);
        return fb;
    }
    float num(const char* suffix, float fb) const {
        std::string bk = std::string("button.") + suffix;
        std::string mk = std::string(self) + "." + suffix;
        if (s.HasKey(mk)) return s.Number(mk, fb);
        if (s.HasKey(bk)) return s.Number(bk, fb);
        return fb;
    }
};

} // namespace

// ---------------------------------------------------------------- ToggleButton

ToggleButton::ToggleButton() : Button() {
    SetVariant("toggle");
    A11y().role = "checkbox";
}

void ToggleButton::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    bool on = !Toggled();
    SetStateBit(ControlState::Checked, on);
    FirePress();
    if (onToggle_) onToggle_(on);
}

void ToggleButton::OnStyleChanged() {
    Button::OnStyleChanged();
    const StyleSnapshot& s = Style();
    Lookup L{ s, "button" };
    // 选中态：浅主色底 + 主色描边 + 主色文字（Fluent ToggleButton 的样子）
    bgRestChecked_ = s.ColorOf("button.checked.bg", Color::Hex(0x190F6CBD));
    bgHoverChecked_ = s.ColorOf("button.checked.bg.hover", Color::Hex(0x290F6CBD));
    bgPressedChecked_ = s.ColorOf("button.checked.bg.pressed", Color::Hex(0x3B0F6CBD));
    fgChecked_ = s.ColorOf("button.checked.fg", Color::Hex(0xFF0F6CBD));
    strokeChecked_ = s.ColorOf("button.checked.stroke", Color::Hex(0xFF0F6CBD));
}

void ToggleButton::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    if (!Toggled()) {
        Button::Paint(renderer, dl, style);
        return;
    }
    // 临时把配色换成选中态再走基类绘制。切完立刻换回来，
    // 免得下一次没选中时还留着蓝底。
    const Color br = bgRest_, bh = bgHover_, bp = bgPressed_;
    const Color f = fg_, st = stroke_, sth = strokeHover_;
    bgRest_ = bgRestChecked_;
    bgHover_ = bgHoverChecked_;
    bgPressed_ = bgPressedChecked_;
    fg_ = fgChecked_;
    stroke_ = strokeChecked_;
    strokeHover_ = strokeChecked_;
    Button::Paint(renderer, dl, style);
    bgRest_ = br;
    bgHover_ = bh;
    bgPressed_ = bp;
    fg_ = f;
    stroke_ = st;
    strokeHover_ = sth;
}

// ---------------------------------------------------------------- RepeatButton

RepeatButton::RepeatButton() : Button() { A11y().role = "button"; }

void RepeatButton::OnPointerDown(const Point&) {
    if (HasState(ControlState::Disabled)) return;
    armed_ = true;
    wait_ = 0.f;
    acc_ = 0.f;
}

void RepeatButton::OnPointerUp(const Point&) { armed_ = false; }

bool RepeatButton::Tick(float dt) {
    if (!armed_) return false;
    if (!HasState(ControlState::Pressed)) { armed_ = false; return false; }
    wait_ += dt;
    if (wait_ < delay_ / 1000.f) return false;
    acc_ += dt;
    bool fired = false;
    while (acc_ >= interval_ / 1000.f) {
        acc_ -= interval_ / 1000.f;
        FirePress();
        fired = true;
    }
    return fired;
}

// ---------------------------------------------------------------- DropDownButton

DropDownButton::DropDownButton() : Button() {
    SetVariant("dropdown");
    A11y().role = "button";
}

void DropDownButton::OnStyleChanged() {
    Button::OnStyleChanged();
    const StyleSnapshot& s = Style();
    Lookup L{ s, "dropdown" };
    arrowSize_ = s.Number("dropdown.arrow", 12.f);
    arrowGap_ = L.num("arrowGap", 6.f);
}

void DropDownButton::SetExpanded(bool on) {
    openM_.Set(on ? 1.f : 0.f, 0.167f, curves::decelerateMid);
    Invalidate();
}

bool DropDownButton::Tick(float dt) {
    bool top = Button::Tick(dt);
    return openM_.Tick(dt) || top;
}

void DropDownButton::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    // 先按普通按钮画，再把箭头补在右侧
    Button::Paint(renderer, dl, style);
    if (rect_.Empty() || !arrow_) return;
    bool dis = HasState(ControlState::Disabled);

    TextSpec g;
    const std::wstring& reg = renderer.FamilyOfFile(L"icons.ttf");
    const std::wstring& fill = renderer.FamilyOfFile(L"icons-filled.ttf");
    g.family = reg.empty() ? fill : reg;
    if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
    g.size = arrowSize_;
    g.align = 1;

    std::wstring ch(1, (wchar_t)arrow_);
    uint32_t h = renderer.AddText(ch, g, g.size);
    Rect b = renderer.TextBounds(h);
    // 贴右边，留 padH（按实测字宽右对齐，避免字体 advance 比设计框窄导致偏右）
    float x = rect_.R() - padH_ - b.w;
    Rect box(x, detail::CenterY(rect_, b.h), b.w, b.h);
    const float deg = 180.f * openM_.Value();
    if (deg > 0.5f) dl.PushRotate(deg, Point(box.CX(), box.CY()));
    dl.Text(h, box, dis ? fgDisabled_ : fg_);
    if (deg > 0.5f) dl.PopTransform();
}

// ---------------------------------------------------------------- SplitButton

SplitButton::SplitButton() : Control("splitbutton") { SetElevationMotion(120.f); }

Rect SplitButton::MainRect() const {
    return Rect(rect_.x, rect_.y, (std::max)(0.f, rect_.w - dropW_), rect_.h);
}

Rect SplitButton::DropRect() const {
    return Rect(rect_.R() - dropW_, rect_.y, dropW_, rect_.h);
}

Color SplitButton::DropBgT(float hovT, float prsT) const {
    return Blend(bgDropRest_, bgDropHover_, bgDropPressed_, hovT, prsT);
}

void SplitButton::OnPointerDown(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    downInDrop_ = DropRect().Contains(p);
    hoverDrop_ = downInDrop_;
}

void SplitButton::OnPointerMove(const Point& p) {
    if (HasState(ControlState::Disabled)) return;
    const bool inDrop = DropRect().Contains(p);
    if (inDrop != hoverDrop_) {
        hoverDrop_ = inDrop;
        Invalidate();
    }
}

void SplitButton::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (downInDrop_) { if (onDrop_) onDrop_(); }
    else if (onPress_) onPress_();
}

void SplitButton::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    Lookup L{ s, "splitbutton" };
    bgRest_ = L.col("bg", Color::Hex(0xFFFFFFFF));
    bgHover_ = L.col("bg.hover", Color::Hex(0xFFF5F5F5));
    bgPressed_ = L.col("bg.pressed", Color::Hex(0xFFE8E8E8));
    bgDisabled_ = L.col("bg.disabled", Color::Hex(0xFFF0F0F0));
    bgDropRest_ = L.col("drop.bg", bgRest_);
    bgDropHover_ = L.col("drop.bg.hover", bgHover_);
    bgDropPressed_ = L.col("drop.bg.pressed", bgPressed_);
    fg_ = L.col("fg", Color::Hex(0xFF1B1B1B));
    fgDisabled_ = L.col("fg.disabled", Color::Hex(0xFFBDBDBD));
    stroke_ = L.col("stroke", Color::Hex(0xFFD1D1D1));
    strokeHover_ = L.col("stroke.hover", Color::Hex(0xFFBDBDBD));
    strokeDisabled_ = L.col("stroke.disabled", Color::Hex(0xFFE5E5E5));
    focusRing_ = L.col("focusRing", Color::Hex(0xFF1B1B1B));
    radius_ = L.num("radius", 4.f);
    padH_ = L.num("paddingH", 12.f);
    minH_ = L.num("minHeight", 32.f);
    gap_ = L.num("gap", 8.f);
    iconSize_ = L.num("icon.size", 16.f);
    dropW_ = L.num("drop.width", 32.f);
    arrowSize_ = L.num("drop.arrow", 12.f);
    spec_.family = s.TextOf("button.font.family", spec_.family.c_str());
    spec_.size = L.num("font.size", 14.f);
    spec_.weight = (int)L.num("font.weight", 400.f);
    spec_.lineHeight = L.num("font.line", 20.f);
    iconFileRegular_ = s.TextOf("button.icon.file.regular", L"icons.ttf");
    iconFileFilled_ = s.TextOf("button.icon.file.filled", L"icons-filled.ttf");
}

Size SplitButton::Measure(const Size& available, Renderer* renderer) {
    float h = minH_;
    float w = padH_ * 2.f + dropW_;
    if (!text_.empty() && renderer) {
        uint32_t handle = renderer->AddText(text_, spec_, 1e6f);
        Rect b = renderer->TextBounds(handle);
        w += b.w;
        h = (std::max)(h, b.h + 8.f);
    } else if (!text_.empty()) {
        w += spec_.size * 2.f;
    }
    if (glyph_) w += gap_ + iconSize_;
    return Size{ (std::min)(w, available.w), (std::min)(h, available.h) };
}

void SplitButton::PaintParts(Renderer& renderer, DrawList& dl) {
    if (rect_.Empty()) return;
    bool dis = HasState(ControlState::Disabled);
    bool foc = HasState(ControlState::Focused) && FocusVisible();

    // 两段各自响应：指针压在下拉段时主段不该跟着亮。
    // 吸附的"在哪一段"也走连续量，指针横着挪过去时是交叉淡变。
    const float hovT = HoverT();
    const float prsT = PressT();
    const float mix = dropMix_.Value();
    const float hovMainT = hovT * (1.f - mix);
    const float hovDropT = hovT * mix;
    const float prsMainT = prsT * (1.f - mix);
    const float prsDropT = prsT * mix;

    Color fg = dis ? fgDisabled_ : fg_;
    Color stroke = dis ? strokeDisabled_ : stroke_.Mix(strokeHover_, hovT);
    float r = EffectiveRadius(radius_, rect_.w, rect_.h);

    // 整块底（圆角），再单独盖下拉段，避免接缝处出现直角
    Color mainBg = dis ? bgDisabled_ : Blend(bgRest_, bgHover_, bgPressed_, hovMainT, prsMainT);
    dl.FillRound(rect_, r, mainBg);
    Rect dr = DropRect();
    Color dbg = dis ? bgDisabled_ : DropBgT(hovDropT, prsDropT);
    // 下拉段是叠在整块底上的第二层，半透明色会被叠两次（比主段深一档），
    // 先把它压平到主段底色再画
    if (dbg.a < 0.999f && mainBg.a >= 0.999f) {
        const float a = dbg.a;
        dbg = Color(dbg.r * a + mainBg.r * (1.f - a),
                    dbg.g * a + mainBg.g * (1.f - a),
                    dbg.b * a + mainBg.b * (1.f - a), 1.f);
    }
    if (dbg.a > 0.f) {
        // 右段：右侧圆角、左侧直角，用矩形 + 右侧圆角矩形叠
        float rr = (std::min)(r * 2.f, dr.w);
        dl.FillRect(Rect(dr.x, dr.y, dr.w - rr, dr.h), dbg);
        dl.FillRound(Rect(dr.R() - rr, dr.y, rr, dr.h), r, dbg);
    }
    if (stroke.a > 0.f) dl.StrokeRound(rect_, r, 1.f, stroke);
    // 分隔线：1px，颜色跟外框同源，从上边一直贯到下边。
    // 两个方向都按设备像素吸附，落在半像素上会被摊成两条半透明边，
    // 看着既比边框粗又比边框浅。
    if (stroke.a > 0.f) {
        const float sc = renderer.Scale() > 0.f ? renderer.Scale() : 1.f;
        const float lx = std::round((dr.x - 0.5f) * sc) / sc;
        const float ty = std::round(rect_.y * sc) / sc;
        const float th = std::round(rect_.h * sc) / sc;
        dl.FillRect(Rect(lx, ty, 1.f, th), stroke);
    }
    if (foc) dl.StrokeRound(rect_.Inflate(2.f), r + 2.f, 2.f, focusRing_);

    // 底边和普通按钮同一条处理：整条压深 8%，按下时收回去。
    // 画在分隔线之后，好让底边那一像素连成一条，而不是被竖线切成两段。
    if (!dis && stroke.a > 0.f) {
        const float k = 0.92f + 0.08f * PressT();
        dl.Underline(rect_, r, Color(stroke.r * k, stroke.g * k, stroke.b * k, stroke.a), 1.f);
    }

    // 主段内容：图标 + 文本，居中于主段
    Rect mr = MainRect();
    float contentW = 0.f;
    Rect tb;
    uint32_t th = 0;
    if (!text_.empty()) {
        th = renderer.AddText(text_, spec_, 1e6f);
        tb = renderer.TextBounds(th);
        contentW += tb.w;
    }
    float iconW = glyph_ ? iconSize_ : 0.f;
    if (glyph_ && !text_.empty()) contentW += gap_ + iconW;
    else contentW += iconW;

    float x = mr.x + (mr.w - contentW) * 0.5f;
    if (glyph_) {
        TextSpec g;
        const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
        g.family = reg.empty() ? renderer.FamilyOfFile(iconFileFilled_) : reg;
        if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
        g.size = iconSize_;
        g.align = 1;
        std::wstring ch(1, (wchar_t)glyph_);
        uint32_t gh = renderer.AddText(ch, g, g.size);
        Rect gb = renderer.TextBounds(gh);
        dl.Text(gh, Rect(x, detail::CenterY(rect_, gb.h), iconSize_, gb.h), fg);
        x += iconW + (text_.empty() ? 0.f : gap_);
    }
    if (th) dl.Text(th, Rect(x, detail::CenterY(rect_, tb.h), tb.w + 1.f, tb.h), fg);
}

void SplitButton::SetExpanded(bool on) {
    dropM_.Set(on ? 1.f : 0.f, 0.167f, curves::decelerateMid);
    Invalidate();
}

bool SplitButton::Tick(float dt) {
    // 指针在两段之间的横向重心：离开控件时收回主段，免得下次进来还亮着下拉段
    dropMix_.Set(HasState(ControlState::Hovered) && hoverDrop_ ? 1.f : 0.f, 0.09f,
                 curves::decelerateMid);
    const bool mixMoved = dropMix_.Tick(dt);
    return dropM_.Tick(dt) || mixMoved;
}

void SplitButton::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    PaintParts(renderer, dl);
    if (!arrow_) return;
    TextSpec g;
    const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
    g.family = reg.empty() ? renderer.FamilyOfFile(iconFileFilled_) : reg;
    if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
    g.size = arrowSize_;
    g.align = 1;
    std::wstring ch(1, (wchar_t)arrow_);
    uint32_t h = renderer.AddText(ch, g, g.size);
    Rect b = renderer.TextBounds(h);
    Rect dr = DropRect();
    Rect box(dr.x + (dr.w - b.w) * 0.5f, detail::CenterY(rect_, b.h), b.w, b.h);
    const float deg = 180.f * dropM_.Value();
    if (deg > 0.5f) dl.PushRotate(deg, Point(box.CX(), box.CY()));
    dl.Text(h, box, HasState(ControlState::Disabled) ? fgDisabled_ : fg_);
    if (deg > 0.5f) dl.PopTransform();
}

// ---------------------------------------------------------------- ToggleSplitButton

ToggleSplitButton::ToggleSplitButton() : SplitButton() {
    SetVariant("togglesplit");
    A11y().role = "checkbox";
}

Color ToggleSplitButton::DropBgT(float hovT, float prsT) const {
    if (Toggled()) {
        // 选中静态态下拉段和主段本就同底，返回全透明让它别叠第二层（叠了会深一档）；
        // hover / press 才回头叠一层半透明做反馈——这里也走连续量，进出不硬切
        return Blend(Color(0.f, 0.f, 0.f, 0.f), Color::Hex(0x1C0F6CBD), Color::Hex(0x2E0F6CBD),
                     hovT, prsT);
    }
    return SplitButton::DropBgT(hovT, prsT);
}

void ToggleSplitButton::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (downInDrop_) {
        bool on = !Toggled();
        SetStateBit(ControlState::Checked, on);
        if (onToggle_) onToggle_(on);
    } else {
        if (onPress_) onPress_();
    }
}

void ToggleSplitButton::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    // 选中时整块走浅主色底 + 主色描边（下拉段由 DropBg 另外处理）
    if (Toggled()) {
        const Color br = bgRest_, bh = bgHover_, bp = bgPressed_;
        const Color f = fg_, st = stroke_, sth = strokeHover_;
        bgRest_ = Color::Hex(0x190F6CBD);
        bgHover_ = Color::Hex(0x290F6CBD);
        bgPressed_ = Color::Hex(0x3B0F6CBD);
        fg_ = Color::Hex(0xFF0F6CBD);
        stroke_ = Color::Hex(0xFF0F6CBD);
        strokeHover_ = stroke_;
        PaintParts(renderer, dl);
        bgRest_ = br;
        bgHover_ = bh;
        bgPressed_ = bp;
        fg_ = f;
        stroke_ = st;
        strokeHover_ = sth;
    } else {
        PaintParts(renderer, dl);
    }

    // 选中时下拉段显示勾，否则显示箭头
    uint32_t cp = Toggled() && check_ ? check_ : arrow_;
    if (!cp) return;
    TextSpec g;
    const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
    const std::wstring& fill = renderer.FamilyOfFile(iconFileFilled_);
    g.family = (Toggled() && check_) ? (fill.empty() ? reg : fill) : (reg.empty() ? fill : reg);
    if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
    g.size = arrowSize_;
    g.align = 1;
    std::wstring ch(1, (wchar_t)cp);
    uint32_t h = renderer.AddText(ch, g, g.size);
    Rect b = renderer.TextBounds(h);
    Rect dr = DropRect();
    Rect box(dr.x + (dr.w - b.w) * 0.5f, detail::CenterY(rect_, b.h), b.w, b.h);
    // 只有箭头才翻，勾是静态标记
    const float deg = (cp == arrow_) ? 180.f * dropM_.Value() : 0.f;
    if (deg > 0.5f) dl.PushRotate(deg, Point(box.CX(), box.CY()));
    dl.Text(h, box, HasState(ControlState::Disabled) ? fgDisabled_
                                                     : (Toggled() ? Color::Hex(0xFF0F6CBD) : fg_));
    if (deg > 0.5f) dl.PopTransform();
}

} // namespace xgui
