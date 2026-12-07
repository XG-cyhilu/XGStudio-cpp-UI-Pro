// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// CommandBarFlyout：一排紧凑图标按钮，放不下时尾巴收进 "…"。
//
// 它就是个能自己算溢出的横向命令条 —— 亮在页面里、塞进 Popover 当右键菜单都行。
// 按钮是 AppBarButton（compact 模式，40×40），所以图标/悬停/焦点都跟命令条一致；
// "…" 自己画，点开是一个 Menu，里面列被收起来的命令。
//
// 卡片底走 Panel::SetCard，圆角和阴影交给宿主的 Popup。

#pragma once

#include "xgui/Panel.h"
#include "xgui/Renderer.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace xgui {

class Menu;

class CommandBarFlyout : public Panel {
public:
    CommandBarFlyout();
    ~CommandBarFlyout() override;

    // 返回命令下标
    int AddCommand(std::wstring label, uint32_t glyph, std::function<void()> cb);
    void ClearCommands();

    int CommandCount() const { return (int)cmds_.size(); }
    // 放不下时是否收进 "…"（默认收）
    void SetOverflow(bool on) { overflow_ = on; Invalidate(); }
    // 当前被收起几条（0 = 全显示）
    int HiddenCount() const { return hidden_; }
    // 执行第 i 条（外部触发时用，比如快捷键）
    void Invoke(int i);

    Size Measure(const Size& available, Renderer* renderer) override;
    void OnStyleChanged() override;

    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerLeave() override;

protected:
    Size MeasureCore(const Size& available, Renderer* renderer) override;
    void ArrangeCore(const Rect& inner) override;
    void PaintCore(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;

private:
    struct Cmd {
        std::wstring label;
        uint32_t glyph = 0;
        std::function<void()> cb;
    };

    void OpenOverflow();

    std::vector<Cmd> cmds_;
    std::vector<Control*> buttons_;   // 和 cmds_ 一一对应，Child 所有权在 Panel
    std::unique_ptr<Menu> menu_;

    Rect overflowRect_;
    bool overflowHot_ = false;
    bool overflowPressed_ = false;
    int hidden_ = 0;
    bool overflow_ = true;

    float btn_ = 40.f;
    float gap_ = 2.f;
    float overW_ = 32.f;

    Color overHover_, overPress_, overFg_;
};

} // namespace xgui
