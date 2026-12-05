// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Avatar：圆形或圆角方块的头像位。现在画姓名缩写；位图头像等 DrawList 支持位图再补。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <string>

namespace xgui {

class Avatar : public Control {
public:
    // 在线状态：PersonPicture 的小圆点
    enum class Presence { None, Online, Away, Busy, Offline };

    Avatar();

    void SetInitials(std::wstring s) { initials_ = std::move(s); }
    const std::wstring& Initials() const { return initials_; }

    void SetCircle(bool on) { circle_ = on; }
    bool IsCircle() const { return circle_; }

    void SetSize(float px) { size_ = px; }
    // 没有缩写时画一个图标占位（没人像的账号）
    void SetIcon(uint32_t codepoint) { icon_ = codepoint; }
    void SetPresence(Presence p) { presence_ = p; presenceSet_ = true; }

    // 单独指定底色（Fluent 常用调色板分配），指定后不再跟 token
    void SetColor(const Color& c) { bg_ = c; bgFromToken_ = false; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    Rect DamageBounds(const Renderer& renderer) const override;

private:
    std::wstring initials_;
    bool circle_ = true;
    float size_ = 32.f;
    TextSpec spec_;
    Color bg_, fg_;
    float squareRadius_ = 4.f;
    bool bgFromToken_ = true;
    uint32_t icon_ = 0;
    Presence presence_ = Presence::None;
    bool presenceSet_ = false;
    Color colorOnline_, colorAway_, colorBusy_, colorOffline_, ringColor_;
    std::wstring iconFile_;
};

} // namespace xgui
