// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 对话框：ContentDialog 的自绘版。模态浮层 = 遮罩 + 居中卡片 + 按钮条。
// 按钮顺序按 Windows 习惯：主操作在右，取消在它左边。

#pragma once

#include "xgui/Popup.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class Renderer;

class Dialog : public Popup {
public:
    Dialog();

    void SetTitle(std::wstring t) { title_ = std::move(t); }
    void SetText(std::wstring t) { text_ = std::move(t); }
    // 0 无按钮 / 1 只有确定 / 2 确定+取消
    void SetButtons(bool primary, bool close);
    void SetPrimaryText(std::wstring t) { primaryText_ = std::move(t); }
    void SetCloseText(std::wstring t) { closeText_ = std::move(t); }
    void SetOnPrimary(std::function<void()> cb) { onPrimary_ = std::move(cb); }
    void SetOnClose(std::function<void()> cb) { onClose_ = std::move(cb); }
    // 卡片宽度（默认 400，Fluent 的 ContentDialog 就这个数）
    void SetCardWidth(float w) { cardW_ = w; }

    Size MeasurePopup(Renderer* r, const Rect& client) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;
    Color Scrim() const override { return scrim_; }

    Rect HitBounds() const override { return client_; }   // 模态：整屏吃掉
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    bool PopupKey(int vk) override;

private:
    Rect PrimaryRect() const;
    Rect CloseRect() const;

    std::wstring title_, text_;
    std::wstring primaryText_ = L"确定", closeText_ = L"取消";
    bool hasPrimary_ = true;
    bool hasClose_ = true;
    float cardW_ = 400.f;

    bool hotPrimary_ = false;
    bool hotClose_ = false;
    int pressed_ = 0;   // 1 主 / 2 关

    Color cardBg_, cardStroke_, titleFg_, textFg_, scrim_;
    Color primaryBg_, primaryBgHover_, primaryFg_, closeBg_, closeBgHover_, closeFg_, closeStroke_;
    float radius_ = 8.f, pad_ = 24.f, btnH_ = 32.f, btnRadius_ = 4.f;
    TextSpec titleSpec_, textSpec_, btnSpec_;

    std::function<void()> onPrimary_, onClose_;
};

} // namespace xgui
