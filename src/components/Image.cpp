// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Image.h"

#include "xgui/Shapes.h"

#include "Support.h"

namespace xgui {

// ---------------------------------------------------------------- Border

Border::Border() : Control("border") {
    A11y().role = "group";
}

void Border::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    if (bgFromToken_) bg_ = s.ColorOf("border.bg", Color::Transparent());
    if (strokeFromToken_) stroke_ = s.ColorOf("border.stroke", Color::Hex(0xFFE0E0E0));
    thickness_ = s.Number("border.thickness", thickness_);
    radius_ = s.Number("border.radius", radius_);
    padH_ = s.Number("border.paddingH", padH_);
    padV_ = s.Number("border.paddingV", padV_);
}

Size Border::Measure(const Size& available, Renderer* r) {
    (void)r;
    // 没有内容时退回一个最小的空壳
    float w = (std::min)(available.w, 120.f);
    float h = (std::min)(available.h, 40.f);
    return Size{ w, h };
}

void Border::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    (void)renderer;
    if (rect_.Empty()) return;
    const float r = EffectiveRadius(radius_, rect_.w, rect_.h);
    if (bg_.a > 0.f) dl.FillRound(rect_, r, bg_);
    if (stroke_.a > 0.f && thickness_ > 0.f) {
        dl.StrokeRound(rect_, r, thickness_, stroke_);
    }
}

// ---------------------------------------------------------------- Image

Image::Image() : Control("image") {}

void Image::SetSource(std::wstring path) {
    path_ = std::move(path);
    handle_ = 0xFFFFFFFFu;
    tried_ = false;
    imgW_ = imgH_ = 0.f;
    Invalidate();
}

void Image::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    radius_ = s.Number("image.radius", radius_);
    placeholderBg_ = s.ColorOf("image.placeholder.bg", Color::Hex(0xFFEDEDED));
    placeholderFg_ = s.ColorOf("image.placeholder.fg", Color::Hex(0xFF8A8A8A));
    iconFile_ = s.TextOf("icon.file.regular", L"icons.ttf");
    if (placeholderGlyph_ == 0) placeholderGlyph_ = 62601;   // image_24_regular
}

Size Image::Measure(const Size& available, Renderer* renderer) {
    // 拿到真实尺寸之前，先占一个 16:9 的位
    float w = imgW_ > 0.f ? imgW_ : 160.f;
    float h = imgH_ > 0.f ? imgH_ : 90.f;
    if (w > available.w) { h *= available.w / w; w = available.w; }
    if (h > available.h) { w *= available.h / h; h = available.h; }
    (void)renderer;
    return Size{ w, h };
}

void Image::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;
    const float r = EffectiveRadius(radius_, rect_.w, rect_.h);

    // 懒加载：路径在第一次绘制时解码，之后只查句柄
    if (handle_ == 0xFFFFFFFFu && !tried_ && !path_.empty()) {
        tried_ = true;
        handle_ = renderer.AddImageFile(path_);
        if (handle_ != 0xFFFFFFFFu) renderer.ImageSize(handle_, &imgW_, &imgH_);
    }

    if (handle_ == 0xFFFFFFFFu || imgW_ <= 0.f || imgH_ <= 0.f) {
        // 占位：灰底 + 图片图标，别让布局塌成空白
        dl.FillRound(rect_, r, placeholderBg_);
        TextSpec g;
        g.family = renderer.FamilyOfFile(iconFile_);
        if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
        g.size = (std::min)(32.f, (std::min)(rect_.w, rect_.h) * 0.4f);
        if (placeholderGlyph_ && g.size >= 8.f) {
            std::wstring ch(1, (wchar_t)placeholderGlyph_);
            uint32_t h = renderer.AddText(ch, g, g.size);
            Rect b = renderer.TextBounds(h);
            dl.Text(h, Rect(rect_.CX() - b.w * 0.5f, rect_.CY() - b.h * 0.5f, b.w, b.h),
                    placeholderFg_);
        }
        return;
    }

    Rect dest = rect_;
    switch (stretch_) {
    case Stretch::Fill:
        break;
    case Stretch::None: {
        float w = (std::min)(imgW_, rect_.w);
        float h = (std::min)(imgH_, rect_.h);
        dest = Rect(rect_.CX() - w * 0.5f, rect_.CY() - h * 0.5f, w, h);
        break;
    }
    case Stretch::Uniform:
    case Stretch::UniformToFill: {
        const bool cover = stretch_ == Stretch::UniformToFill;
        float sx = rect_.w / imgW_;
        float sy = rect_.h / imgH_;
        float s = cover ? (std::max)(sx, sy) : (std::min)(sx, sy);
        float w = imgW_ * s;
        float h = imgH_ * s;
        dest = Rect(rect_.CX() - w * 0.5f, rect_.CY() - h * 0.5f, w, h);
        break;
    }
    }

    // 铺满模式会超出控件框，必须裁；其余模式也裁一下，避免圆角外的像素漏出来
    dl.PushClip(rect_);
    dl.Bitmap(handle_, dest, radius_);
    dl.PopClip();
}

} // namespace xgui
