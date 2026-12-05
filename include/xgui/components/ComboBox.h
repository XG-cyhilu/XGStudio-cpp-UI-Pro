// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 下拉框：收起来是一条带箭头的输入框外观，点开弹 Menu。
// 键盘：上下直接换选项（不用展开），Alt+Down 展开，回车落定。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace xgui {

class Menu;

class ComboBox : public Control {
public:
    ComboBox();
    ~ComboBox() override;

    void AddItem(std::wstring text);
    void SetItems(const std::vector<std::wstring>& items);
    size_t Count() const { return items_.size(); }

    void SetSelected(int i);
    int Selected() const { return selected_; }
    std::wstring SelectedText() const;
    void SetPlaceholder(std::wstring t) { placeholder_ = std::move(t); }
    void SetOnChange(std::function<void(int)> cb) { onChange_ = std::move(cb); }

    // 箭头、勾选图标由调用方喂（图标字体因平台而异）
    void SetGlyphs(uint32_t chevron, uint32_t check) { chevron_ = chevron; check_ = check; }

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    void OnStyleChanged() override;

    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 0; }
    void OnPointerDown(const Point& p) override;
    void OnActivate() override;
    void OnKeyDown(int vk) override;

    void OpenDrop();
    void CloseDrop();
    bool DropOpen() const;

private:
    void SyncDrop();

    std::vector<std::wstring> items_;
    int selected_ = -1;
    std::wstring placeholder_;

    std::unique_ptr<Menu> menu_;
    uint32_t chevron_ = 0;
    uint32_t check_ = 0;

    Color bg_, bgHover_, bgPressed_, bgDisabled_, fg_, fgPlaceholder_, fgDisabled_, chevronColor_,
        stroke_, strokeHover_, focusRing_;
    float radius_ = 4.f, padH_ = 12.f, minH_ = 32.f, chevronSize_ = 12.f, gap_ = 8.f;
    TextSpec spec_;
    std::wstring iconFile_;

    std::function<void(int)> onChange_;
};

} // namespace xgui
