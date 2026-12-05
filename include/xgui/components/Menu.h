// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 菜单：MenuFlyout 的自绘版。挂在 Popup 上，条目自己画。
// 支持图标、快捷键文本、勾选、危险项、分隔线。

#pragma once

#include "xgui/Popup.h"
#include "xgui/Renderer.h"

#include <string>
#include <vector>

namespace xgui {

class Renderer;

class Menu : public Popup {
public:
    Menu();

    // 返回条目下标，方便后面 SetChecked / SetEnabled
    size_t AddItem(std::wstring text, uint32_t glyph = 0);
    size_t AddItem(std::wstring text, std::wstring shortcut, uint32_t glyph = 0);
    size_t AddToggle(std::wstring text, bool checked, uint32_t glyph = 0);
    void AddSeparator();

    void SetChecked(size_t i, bool on);
    bool Checked(size_t i) const;
    void SetEnabledItem(size_t i, bool on);
    void SetText(size_t i, std::wstring text);
    // 危险项：文字换成错误色
    void SetDanger(size_t i, bool on);
    size_t Count() const { return items_.size(); }

    // 点了某项：回调里参数是下标（分隔线不会触发）
    void SetOnPick(std::function<void(size_t)> cb) { onPick_ = std::move(cb); }
    void SetMinWidth(float w) { minW_ = w; }
    // 打开时默认高亮哪一项（-1 无）
    void SetActiveItem(int i) { active_ = i; }
    // 勾选用的码位（图标字体因平台而异，由调用方喂）
    void SetCheckGlyph(uint32_t cp) { checkGlyph_ = cp; }
    // 覆盖式下拉（ComboBox 用）：让第 idx 行正好压在锚点控件上
    void SetCoverRow(int idx) { coverRow_ = idx; }

    Size Measure(const Size& available, Renderer* renderer) override {
        (void)available; (void)renderer;
        return Size{ rect_.w, rect_.h };   // 尺寸由 MeasurePopup 定，这里只满足接口
    }
    Size MeasurePopup(Renderer* r, const Rect& client) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    bool OnWheel(const Point& p, float delta) override;
    bool PopupKey(int vk) override;

private:
    struct Item {
        std::wstring text;
        std::wstring shortcut;
        uint32_t glyph = 0;
        bool separator = false;
        bool danger = false;
        bool checked = false;
        bool enabled = true;
    };

    int IndexAt(const Point& p) const;
    bool HasIconColumn() const;
    float RowTop(size_t i) const;
    void Activate(int idx);

    std::vector<Item> items_;
    int hot_ = -1;
    int pressed_ = -1;
    int active_ = -1;
    int coverRow_ = -1;
    float minW_ = 0.f;
    uint32_t checkGlyph_ = 0;
    // 滚动：内容比视口高时才有意义，滚轮改 scrollY_
    float scrollY_ = 0.f;
    float contentH_ = 0.f;

    // 样式
    Color cardBg_, cardStroke_, itemFg_, itemFgDisabled_, itemHover_, accent_, dangerFg_, sepColor_;
    float radius_ = 8.f, padV_ = 4.f, padH_ = 4.f, rowH_ = 32.f, rowPadX_ = 12.f;
    float iconSize_ = 16.f, gap_ = 10.f, shortcutGap_ = 24.f, sepH_ = 9.f;
    TextSpec spec_, shortcutSpec_;

    std::function<void(size_t)> onPick_;
};

} // namespace xgui
