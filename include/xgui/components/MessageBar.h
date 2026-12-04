// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 消息条：InfoBar 的自绘版。内联控件，不是浮层。
// 四态配色 + 左侧状态图标 + 标题/正文 + 可选操作按钮 + 关闭。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>

namespace xgui {

enum class BarSeverity { Info, Success, Warning, Error };

class MessageBar : public Control {
public:
    MessageBar();

    void SetSeverity(BarSeverity s);
    BarSeverity Severity() const { return severity_; }
    void SetTitle(std::wstring t) { title_ = std::move(t); }
    void SetText(std::wstring t) { text_ = std::move(t); }
    void SetClosable(bool c) { closable_ = c; }
    void SetOnClose(std::function<void()> cb) { onClose_ = std::move(cb); }
    // 右侧操作按钮（比如"重试"）
    void SetAction(std::wstring label, std::function<void()> cb);
    // 图标码位由调用方喂（图标字体因平台而异）
    void SetGlyphs(uint32_t info, uint32_t success, uint32_t warning, uint32_t error, uint32_t close);

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    bool Interactive() const override { return true; }
    Rect HitBounds() const override;
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnKeyDown(int vk) override;

private:
    Rect CloseRect() const;
    Rect ActionRect() const;
    void ColorsFor(Color& fill, Color& band);

    BarSeverity severity_ = BarSeverity::Info;
    std::wstring title_, text_, actionLabel_;
    bool closable_ = true;
    bool hotClose_ = false;
    bool hotAction_ = false;

    uint32_t gInfo_ = 0, gSuccess_ = 0, gWarning_ = 0, gError_ = 0, gClose_ = 0;

    Color fg_, fgSub_, closeFg_, actionFg_;
    float radius_ = 4.f, padX_ = 12.f, padY_ = 10.f, iconSize_ = 16.f, gap_ = 12.f;
    TextSpec titleSpec_, textSpec_;

    std::function<void()> onClose_;
    std::function<void()> onAction_;
};

} // namespace xgui
