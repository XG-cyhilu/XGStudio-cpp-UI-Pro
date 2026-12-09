// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Button.h"

#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

Button::Button() : Control("button") {
    SetElevationMotion(120.f);
}

void Button::OnActivate() {
    if (HasState(ControlState::Disabled)) return;
    if (onPress_) onPress_();
}

void Button::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    // 变体层优先，读不到回落 button 基座——变体只需要写差异项
    auto col = [&](const char* suffix, const Color& fb) {
        std::string vk = s.Prefix() + "." + suffix;
        if (s.HasKey(vk)) return s.ColorOf(vk, fb);
        std::string bk = std::string("button.") + suffix;
        if (s.HasKey(bk)) return s.ColorOf(bk, fb);
        return fb;
    };
    auto num = [&](const char* suffix, float fb) {
        std::string vk = s.Prefix() + "." + suffix;
        if (s.HasKey(vk)) return s.Number(vk, fb);
        std::string bk = std::string("button.") + suffix;
        if (s.HasKey(bk)) return s.Number(bk, fb);
        return fb;
    };

    bgRest_ = col("bg", Color::Transparent());
    bgHover_ = col("bg.hover", bgRest_);
    bgPressed_ = col("bg.pressed", bgHover_);
    bgDisabled_ = col("bg.disabled", Color::Hex(0xFFF0F0F0));
    fg_ = col("fg", Color::Hex(0xFF1B1B1B));
    fgDisabled_ = col("fg.disabled", Color::Hex(0xFFBDBDBD));
    fgPressed_ = col("fg.pressed", fg_);
    stroke_ = col("stroke", Color::Transparent());
    strokeHover_ = col("stroke.hover", stroke_);
    strokeDisabled_ = col("stroke.disabled", Color::Hex(0xFFE5E5E5));
    focusRing_ = col("focusRing", Color::Hex(0xFF1B1B1B));

    radius_ = num("radius", radius_);
    padH_ = num("paddingH", padH_);
    // 纯图标按钮按 Fluent 的 IconButton 走：左右只留 4，否则 32×32 里
    // 12 的内边距会把图标顶到右边，怎么调都居中不了
    if (text_.empty() && glyph_) padH_ = num("paddingH.icon", 4.f);
    minH_ = num("minHeight", minH_);
    gap_ = num("gap", gap_);
    iconSize_ = num("icon.size", iconSize_);
    spec_.family = s.TextOf("font.family", spec_.family.c_str());
    spec_.size = num("font.size", 14.0f);
    spec_.weight = (int)num("font.weight", 400.0f);
    spec_.lineHeight = num("font.line", 20.0f);
    iconFileRegular_ = s.TextOf("button.icon.file.regular", L"icons.ttf");
    iconFileFilled_ = s.TextOf("button.icon.file.filled", L"icons-filled.ttf");
}

Size Button::Measure(const Size& available, Renderer* renderer) {
    float h = minH_;
    float w = padH_ * 2.f;
    if (!text_.empty()) {
        if (renderer) {
            uint32_t handle = renderer->AddText(text_, spec_, 1e6f);
            Rect b = renderer->TextBounds(handle);
            w += b.w;
            h = (std::max)(h, b.h + 8.f);
        } else {
            w += spec_.size * 2.f;
        }
    }
    if (glyph_) {
        // 图标在布局里固定按字号占位；居中对齐会按 layout 宽度摆，容易整体偏右，
        // 所以统一用左对齐 + 自己算位置。
        float iw = iconSize_;
        if (renderer) {
            TextSpec g;
            const std::wstring& reg = renderer->FamilyOfFile(iconFileRegular_);
            const std::wstring& fill = renderer->FamilyOfFile(iconFileFilled_);
            g.family = glyphFilled_ ? (fill.empty() ? reg : fill) : (reg.empty() ? fill : reg);
            if (g.family.empty()) g.family = detail::PickIconFont(*renderer, L"");
            g.size = iconSize_;
            std::wstring ch(1, (wchar_t)glyph_);
            // 左对齐 + maxWidth 取字号：布局宽就正好是字形推进宽度
            renderer->AddText(ch, g, iconSize_);
        }
        w += text_.empty() ? iw : gap_ + iw;
    }
    // 右侧还要给装饰（下拉箭头）留位置，否则内容居中会把箭头压到字上
    w += ContentInsetRight();
    w = (std::min)(w, available.w);
    return Size{ w, (std::min)(h, available.h) };
}

void Button::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) {
    (void)style;
    if (rect_.Empty()) return;

    bool dis = HasState(ControlState::Disabled);
    bool foc = HasState(ControlState::Focused) && FocusVisible();

    // 颜色走连续过渡：rest → hover → press，避免鼠标扫过时一片闪
    float hovT = HoverT();
    float prsT = PressT();
    Color bg = dis ? bgDisabled_ : Blend(bgRest_, bgHover_, bgPressed_, hovT, prsT);
    Color stroke = dis ? strokeDisabled_ : Blend(stroke_, strokeHover_, strokeHover_, hovT, prsT);
    Color fg = dis ? fgDisabled_ : fg_.Mix(fgPressed_, prsT);

    float r = EffectiveRadius(radius_, rect_.w, rect_.h);
    if (bg.a > 0.f) dl.FillRound(rect_, r, bg);
    if (stroke.a > 0.f) dl.StrokeRound(rect_, r, 1.f, stroke);
    // 底边不额外加宽，只把这一条换成深一档的颜色：外框 1px 被它整段盖掉，
    // 四边仍然都是 1px，差别只在底部深 8%。按下去这 8% 收回去——按钮压平了，
    // 底下那条"承重"的暗线也就没了。
    // 只给"有描边"的按钮画，primary（填充）、subtle / transparent（无框）都拿不到
    if (!dis && stroke.a > 0.f) {
        float k = 0.92f + 0.08f * prsT;
        Color bottom(stroke.r * k, stroke.g * k, stroke.b * k, stroke.a);
        dl.Underline(rect_, r, bottom, 1.f);
    }

    // 焦点环：贴边外扩 2，Fluent 是双环，这里先用单环顶住
    if (foc) dl.StrokeRound(rect_.Inflate(2.f), r + 2.f, 2.f, focusRing_);

    // 内容（图标 + 文本）整体居中。字号跟着按钮自己的尺寸走：minH 是标准档，
    // 按钮比标准档高就按高度等比放大（封顶 1.5 倍，免得 96 高的块里出现 40pt 的字）；
    // 宽度或高度放不下就往下缩，缩到 0.7 倍还不够就交给省略号。
    // 之前是"字号定死、原地画出去"，字会压在按钮外面。
    const float unitH = (minH_ > 0.f) ? (rect_.h / minH_) : 1.f;
    float sc = (std::min)(1.5f, (std::max)(1.0f, unitH));
    float availW = rect_.w - padH_ * 2.f - ContentInsetRight();
    if (glyph_) availW -= iconSize_ * sc + (text_.empty() ? 0.f : (std::max)(gap_, 8.f));
    if (availW < 4.f) availW = 4.f;

    TextSpec ts = spec_;
    // 行高必须跟着字号一起放：theme 里的 button.font.line 是按 14pt 那一档写死的
    // （20），字号被调到 24 的时候行高还是 20，TextBounds 报 20 高、字却画 32 高，
    // 量出来"放得下"其实放不下。行高明显小于字号本身时，按 1.4 倍的行距重算。
    const float lineRatio = (spec_.lineHeight >= spec_.size * 1.15f)
                                ? (spec_.lineHeight / spec_.size)
                                : 1.4f;
    Rect tb;
    uint32_t th = 0;
    if (!text_.empty()) {
        ts.size = spec_.size * sc;
        ts.lineHeight = ts.size * lineRatio;
        th = renderer.AddText(text_, ts, 1e6f);
        tb = renderer.TextBounds(th);
        // 实测一轮缩一轮：字宽和字高都会随字号一起变，按一次比例算不准。
        // 下限 9pt——再小就不是字了，剩下的交给省略号。
        const float fitH = rect_.h - 4.f;
        for (int pass = 0; pass < 4 && tb.w > 0.f; ++pass) {
            float k = 1.f;
            if (tb.w > availW) k = (std::min)(k, availW / tb.w);
            if (tb.h > fitH) k = (std::min)(k, fitH / tb.h);
            if (k >= 0.999f) break;
            const float ns = (std::max)(9.f, ts.size * k);
            if (ns >= ts.size - 0.05f) break;
            ts.size = ns;
            ts.lineHeight = ns * lineRatio;
            th = renderer.AddText(text_, ts, 1e6f);
            tb = renderer.TextBounds(th);
        }
        // 缩到下限仍然放不下：横向改走省略号，宁可少显示也不画出框外
        if (tb.w > availW + 0.5f) {
            ts.ellipsis = true;
            th = renderer.AddText(text_, ts, availW);
            tb = renderer.TextBounds(th);
        }
    }

    // 图标跟着同一个比例缩，否则大按钮里图标还是 16，比字还矮
    const float iconSc = iconSize_ * sc;
    uint32_t gh = 0;
    Rect gb;
    float iconW = 0.f;
    if (glyph_) {
        TextSpec g;
        const std::wstring& reg = renderer.FamilyOfFile(iconFileRegular_);
        const std::wstring& fill = renderer.FamilyOfFile(iconFileFilled_);
        g.family = glyphFilled_ ? (fill.empty() ? reg : fill) : (reg.empty() ? fill : reg);
        if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
        g.size = iconSc;
        std::wstring ch(1, (wchar_t)glyph_);
        gh = renderer.AddText(ch, g, iconSc);
        gb = renderer.TextBounds(gh);
        iconW = iconSc;   // 布局按字号占位，不跟字体 advance 浮动
    }

    float contentW = (th ? tb.w : 0.f) + (gh ? iconW : 0.f);
    if (th && gh) contentW += (std::max)(gap_, 8.f);
    float x = rect_.x + (rect_.w - contentW - ContentInsetRight()) * 0.5f;
    if (x < rect_.x + padH_) x = rect_.x + padH_;   // 挤到放不下时贴左，别顶出边界
    if (x + contentW > rect_.x + rect_.w - padH_) x = rect_.x + rect_.w - padH_ - contentW;
    if (x < rect_.x + 2.f) x = rect_.x + 2.f;
    if (gh) {
        dl.Text(gh, Rect(x, detail::CenterY(rect_, gb.h), iconW, gb.h), fg);
        x += iconW + (th ? (std::max)(gap_, 8.f) : 0.f);
    }
    if (th) {
        float ty = detail::CenterY(rect_, tb.h);
        if (ty > rect_.y + rect_.h - tb.h - 2.f) ty = rect_.y + rect_.h - tb.h - 2.f;
        if (ty < rect_.y + 2.f) ty = rect_.y + 2.f;
        dl.Text(th, Rect(x, ty, tb.w + 1.f, tb.h), fg);
    }
}

} // namespace xgui
