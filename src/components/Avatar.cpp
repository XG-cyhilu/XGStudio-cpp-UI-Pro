// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Avatar.h"

#include "xgui/Renderer.h"

#include "Support.h"

namespace xgui {

Avatar::Avatar() : Control("avatar") {
    spec_.size = 14.f;
    spec_.weight = 600;
    spec_.align = 1;
    A11y().role = "image";
}

void Avatar::OnStyleChanged() {
    const StyleSnapshot& s = Style();
    fg_ = s.ColorOf("fg", Color::Hex(0xFFFFFFFF));
    size_ = s.Number("size", size_);
    squareRadius_ = s.Number("radius", squareRadius_);
    if (bgFromToken_) bg_ = s.ColorOf("bg", Color::Hex(0xFF0F6CBD));
    colorOnline_ = s.ColorOf("avatar.online", Color::Hex(0xFF13A10E));
    colorAway_ = s.ColorOf("avatar.away", Color::Hex(0xFFF7B500));
    colorBusy_ = s.ColorOf("avatar.busy", Color::Hex(0xFFC42B1C));
    colorOffline_ = s.ColorOf("avatar.offline", Color::Hex(0xFF8A8A8A));
    ringColor_ = s.ColorOf("avatar.presence.ring", Color::Hex(0xFFFFFFFF));
    iconFile_ = s.TextOf("icon.file.regular", L"icons.ttf");
    // 字号跟直径走：40→16、32→14、24→12，别让大头上顶着一个小字
    float fs = s.Number("font.size", 0.f);
    if (fs <= 0.f) fs = Clampf(size_ * 0.4f, 11.f, 24.f);
    spec_.size = fs;
    spec_.weight = (int)s.Number("font.weight", (float)spec_.weight);
}

void Avatar::SetSource(std::wstring path) {
    path_ = std::move(path);
    image_ = 0xFFFFFFFFu;
    imageTried_ = false;
    Invalidate();
}

Size Avatar::Measure(const Size& available, Renderer* r) {
    (void)r;
    float box = (std::min)(size_, (std::min)(available.w, available.h));
    if (box <= 0.f) box = size_;
    return Size{ box, box };
}

Rect Avatar::DamageBounds(const Renderer& renderer) const {
    return rect_.Inflate(4.f);
}

void Avatar::Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot&) {
    if (rect_.Empty()) return;

    const float radius = circle_ ? rect_.h * 0.5f : (std::min)(squareRadius_, rect_.h * 0.5f);

    // 位图优先：解码一次，之后只查句柄。圆形头像靠 Bitmap 的圆角蒙版裁，
    // 半径给半高（几何那层会自己夹到不超过半宽），出来就是正圆。
    bool drewImage = false;
    if (!path_.empty()) {
        if (image_ == 0xFFFFFFFFu && !imageTried_) {
            imageTried_ = true;
            image_ = renderer.AddImageFile(path_);
        }
        if (image_ != 0xFFFFFFFFu) {
            dl.Bitmap(image_, rect_, radius);
            drewImage = true;
        }
    }

    // 位图底不画底色：透明 PNG 的边缘要透出后面的东西
    if (!drewImage) {
        dl.FillRound(rect_, radius, bg_);

        if (!initials_.empty()) {
            uint32_t h = renderer.AddText(initials_, spec_, rect_.w);
            Rect b = renderer.TextBounds(h);
            dl.Text(h, Rect(rect_.x, detail::CenterY(rect_, b.h), rect_.w, b.h), fg_);
        } else if (icon_) {
            TextSpec g;
            g.family = renderer.FamilyOfFile(iconFile_);
            if (g.family.empty()) g.family = detail::PickIconFont(renderer, L"");
            g.size = Clampf(rect_.w * 0.6f, 12.f, 40.f);
            std::wstring ch(1, (wchar_t)icon_);
            uint32_t h = renderer.AddText(ch, g, g.size);
            Rect b = renderer.TextBounds(h);
            dl.Text(h, Rect(rect_.CX() - b.w * 0.5f, detail::CenterY(rect_, b.h), b.w, b.h), fg_);
        }
    }

    // 在线状态点：贴右下角，外面一圈同底色描边把它和头像切开
    if (presence_ == Presence::None) return;
    Color c = colorOffline_;
    switch (presence_) {
    case Presence::Online: c = colorOnline_; break;
    case Presence::Away: c = colorAway_; break;
    case Presence::Busy: c = colorBusy_; break;
    default: break;
    }
    const float d = Clampf(rect_.w * 0.28f, 8.f, 16.f);
    const Point pc(rect_.R() - d * 0.5f - 1.f, rect_.B() - d * 0.5f - 1.f);
    dl.Circle(pc, d * 0.5f + 2.f, ringColor_);
    dl.Circle(pc, d * 0.5f, c);
}

} // namespace xgui
