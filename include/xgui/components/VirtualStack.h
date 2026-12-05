// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// VirtualStack：把"一页内容"当成虚拟滚动列表。
//
// 和 VirtualList 的区别是粒度：VirtualList 的每一项是几段文本（自己画），
// VirtualStack 的每一项是**一个真实控件树**（按钮、卡片、选项、嵌套列表）。
// 滚出视口的项不会销毁，而是进回收池，下一个进场的项复用它、改数据。
//
// 高度是变长的：每项量一次就记住（heights_），没量过的用 HeightProvider 估。
// 前缀和（prefix_）负责把滚动偏移换算成"第几项、项内多少像素"。
//
// 为什么这样能撑住一万项：creator 只在首次进场时跑一次，之后都是 binder；
// 同时存在的控件 = 视口里那几项 + 池里几项，和总项数无关。

#pragma once

#include "xgui/Control.h"

#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace xgui {

class VirtualStack : public Control {
public:
    using Creator = std::function<Control*(int index)>;
    using Binder = std::function<void(int index, Control* item)>;
    using Releaser = std::function<void(int index, Control* item)>;
    // 每个 item 的种类：同种才能互相复用（按钮卡片不能回收成嵌套列表）
    using KindOf = std::function<int(int index)>;
    // 未实测高度时的估值；返回 <= 0 表示按固定 RowHeight 算
    using HeightOf = std::function<float(int index, float availableW)>;

    VirtualStack();

    void SetItemCount(int n);
    int ItemCount() const { return count_; }

    void SetCreator(Creator f) { creator_ = std::move(f); }
    void SetBinder(Binder f) { binder_ = std::move(f); }
    void SetReleaser(Releaser f) { releaser_ = std::move(f); }
    void SetKindProvider(KindOf f) { kindOf_ = std::move(f); }
    void SetHeightProvider(HeightOf f) { heightOf_ = std::move(f); }

    void SetGap(float g) { gap_ = g; InvalidateHeights(); }
    float Gap() const { return gap_; }
    // 估值兜底高度（没有 HeightProvider 时用）
    void SetEstimate(float h) { estimate_ = h; InvalidateHeights(); }

    float ContentHeight() const;
    // 当前真正存在的控件数（含池）。虚拟化的验收指标。
    int LiveCount() const { return (int)instances_.size(); }
    int PoolCount() const { return (int)pool_.size(); }
    int FirstVisible() const { return lastFirst_; }
    int LastVisible() const { return lastLast_; }

    // 把某项滚进视口（会通过父 ScrollView 落位）
    void ScrollToIndex(int index);

    Size Measure(const Size& available, Renderer* renderer) override;
    void Arrange(const Rect& r) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    Rect DamageBounds(const Renderer& renderer) const override;

    bool Interactive() const override { return true; }
    // 正在显示的 item 要继续跑动画（复选框打勾、子列表追平滑位置）
    bool Tick(float dt) override;
    void OnPointerDown(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerLeave() override;
    bool OnWheel(const Point& p, float delta) override;

private:
    struct Instance {
        Control* c = nullptr;
        int kind = 0;
        int index = -1;   // -1 = 在池里
    };

    void InvalidateHeights();
    void RebuildPrefix();
    float OffsetOf(int index) const;      // 第 index 项的顶边（内容坐标，相对 rect_.y）
    int IndexAtY(float y) const;          // 局部 y -> 项下标
    Rect Viewport() const;
    float HeightFor(int index, float w);  // 实测优先，否则估值
    Control* TakeFromPool(int kind);
    void ReturnToPool(size_t slot);
    Control* EnsureItem(int index, float w, Renderer* renderer);
    Control* HitChild(const Point& p) const;
    void LayoutWindow(Renderer* renderer, bool measureOnly);

    int count_ = 0;
    float gap_ = 12.f;
    float estimate_ = 120.f;
    float contentH_ = 0.f;

    Creator creator_;
    Binder binder_;
    Releaser releaser_;
    KindOf kindOf_;
    HeightOf heightOf_;

    // 所有创建过的实例（含池），负责析构
    std::vector<std::unique_ptr<Control>> owned_;
    std::vector<Instance> instances_;   // 与 owned_ 一一对应
    std::vector<size_t> pool_;          // instances_ 的下标

    std::vector<float> heights_;        // <0 未实测
    std::vector<float> prefix_;         // prefix_[i] = 前 i 项累计（含 gap）

    int lastFirst_ = 0;
    int lastLast_ = 0;
    float lastW_ = 0.f;

    // 深层命中：谁在被 hover / 被按下（用来给子控件发离开与激活）
    Control* hoverChild_ = nullptr;
    Control* pressedChild_ = nullptr;

    std::map<int, size_t> live_;        // index -> instances_ 下标
};

} // namespace xgui
