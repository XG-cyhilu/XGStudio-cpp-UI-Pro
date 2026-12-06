// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// SectionPage：把"一页内容"描述成一串分节，整页就是一个虚拟列表。
//
// 和 VirtualStack 的分工：VirtualStack 管"哪些项在场、放哪儿"，SectionPage 管
// "一页该长什么样"——每节 = 标题 + 可选说明 + 一块内容，内容可以是任意控件树
// （一排按钮、一张卡片、一个再嵌列表的容器都行）。
//
// 为什么要它：现在的页面是"一次性把整页控件建好，靠宿主平移滚动"，几十个控件
// 无所谓；页面一长（几百节）就全是布局和绘制的固定成本。套上 SectionPage 之后，
// 滚出视口的节连控件都不存在，页面长度不再影响帧时间。
//
// 迁移方式很直接：把 BuildXxx 里"Section(...) + y 累加"的那几段，各抄成一个
// Section 的 build（内容左上角从 (0,0) 起、宽度吃满），标题交给 title 字段。

#pragma once

#include "xgui/Control.h"
#include "xgui/components/ScrollView.h"

#include <functional>
#include <string>
#include <vector>

namespace xgui {

class VirtualStack;

class SectionPage : public ScrollView {
public:
    // 名字不叫 Section：宿主里往往已经有一个 Section() 辅助函数，
    // 建个同名类会把函数名整片遮住（类型名优先于函数名）。
    struct Entry {
        std::wstring title;    // 段标题，空表示没有标题行
        std::wstring note;     // 标题下的小字说明，空表示省略
        float estimate = 96.f; // 没实测前的估值，只影响滚动条长度
        // 内容：坐标从 (0,0) 起，宽度 = 可用宽，高度自己量。返回值归 SectionPage 所有。
        std::function<Control*()> build;
    };

    SectionPage();
    ~SectionPage() override;

    // 一次性替换所有分节（会先作废场上所有实例）
    void SetSections(std::vector<Entry> secs);
    int SectionCount() const { return (int)sections_.size(); }

    void SetGap(float g);

    // 当前真正存在的节数（虚拟化的验收指标）
    int LiveCount() const;
    int FirstVisible() const;
    int LastVisible() const;
    void ScrollToSection(int index);

    VirtualStack* Stack() const { return stack_; }

private:
    std::vector<Entry> sections_;
    VirtualStack* stack_ = nullptr;
    float gap_ = 12.f;
};

} // namespace xgui
