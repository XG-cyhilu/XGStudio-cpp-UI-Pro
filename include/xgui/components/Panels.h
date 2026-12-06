// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 布局面板：Grid / WrapPanel / Canvas。
//
// 三个都继承 Panel（父子布局的地基），所以可以互相嵌套，也可以塞进
// ScrollView / VirtualStack / SectionPage 里当一块内容。
//
// 坐标都是绝对坐标，和库里的其它容器一致。

#pragma once

#include "xgui/Panel.h"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace xgui {

// ---- Grid：行列轨道 + 跨行跨列 ----
//
// 轨道写法照 XAML：`"auto,*,120"`、`"*,2*,auto"`。三档：
//   auto  取决于该轨道里子控件的期望尺寸
//   *     剩余空间按权重分（`*` 就是 `1*`）
//   120   固定 120 DIP
//
// 简化：跨多列的子控件不参与 auto 列宽计算（只按起始列算），跨列的需求会和
// 真实值差一点。混合 auto + star 时，auto 先吃掉自己的需求，剩下的给 star。
class Grid : public Panel {
public:
    Grid();

    // 每次调用整份替换。空字符串等于"全 auto"退化成 StackPanel 的效果
    void SetColumns(const std::string& spec);
    void SetRows(const std::string& spec);
    void SetCell(Control* c, int row, int col, int rowSpan = 1, int colSpan = 1);
    // 子控件是否占满整个格子。默认 true（XAML 的 Stretch）；设成 false 就按
    // 它自己的期望尺寸摆在格子左上角 —— 按钮、标签这类不该被拉成整行宽。
    void SetCellStretch(Control* c, bool on) {
        if (!c) return;
        if (on) noStretch_.erase(c);
        else noStretch_.insert(c);
        Invalidate();
    }
    void SetGap(float h, float v) {
        gapH_ = h;
        gapV_ = v;
        Invalidate();
    }

    int ColumnCount() const { return (int)cols_.size(); }
    int RowCount() const { return (int)rows_.size(); }
    // 上一次排完之后某列的宽度 / 某行的高度（自检与调试用）
    float ColumnWidth(int i) const {
        return i >= 0 && i < (int)cols_.size() ? cols_[(size_t)i].actual : 0.f;
    }
    float RowHeight(int i) const {
        return i >= 0 && i < (int)rows_.size() ? rows_[(size_t)i].actual : 0.f;
    }

protected:
    Size MeasureCore(const Size& available, Renderer* renderer) override;
    void ArrangeCore(const Rect& inner) override;

private:
    enum class TrackKind { Pixel, Auto, Star };
    struct Track {
        TrackKind kind = TrackKind::Auto;
        float value = 1.f;   // Pixel: DIP / Star: 权重
        float actual = 0.f;  // 上一次解出来的尺寸
    };
    struct Cell {
        int row = 0, col = 0, rowSpan = 1, colSpan = 1;
    };

    static std::vector<Track> Parse(const std::string& spec);
    // 解一维轨道：pixel 先占，auto 取子控件需求，star 分剩余
    void SolveAxis(std::vector<Track>& tracks, float available, bool horizontal);

    std::vector<Track> cols_;
    std::vector<Track> rows_;
    std::unordered_map<Control*, Cell> cells_;
    std::unordered_set<Control*> noStretch_;
    float gapH_ = 0.f;
    float gapV_ = 0.f;
};

// ---- WrapPanel：自动换行 ----
//
// Horizontal（默认）：从左到右排，排不下换行，行高取行内最高。
// Vertical：从上到下排，排不下换列，列宽取列内最宽。
class WrapPanel : public Panel {
public:
    enum class Orientation { Horizontal, Vertical };

    WrapPanel();

    void SetOrientation(Orientation o) {
        orient_ = o;
        Invalidate();
    }
    void SetGap(float h, float v) {
        gapH_ = h;
        gapV_ = v;
        Invalidate();
    }
    // 每行的"格子宽"：给 0 表示按子控件自身宽度紧排
    void SetItemWidth(float w) {
        itemW_ = w;
        Invalidate();
    }

protected:
    Size MeasureCore(const Size& available, Renderer* renderer) override;
    void ArrangeCore(const Rect& inner) override;

private:
    Orientation orient_ = Orientation::Horizontal;
    float gapH_ = 8.f;
    float gapV_ = 8.f;
    float itemW_ = 0.f;
};

// ---- Canvas：绝对定位 ----
//
// 子控件用 SetLeft/SetTop 定位；没设的按 0 算。自身尺寸取"最右下角"。
class Canvas : public Panel {
public:
    Canvas();

    void SetPosition(Control* c, float left, float top);
    void SetLeft(Control* c, float v);
    void SetTop(Control* c, float v);
    float LeftOf(Control* c) const;
    float TopOf(Control* c) const;

protected:
    Size MeasureCore(const Size& available, Renderer* renderer) override;
    void ArrangeCore(const Rect& inner) override;

private:
    struct Pos {
        float left = 0.f;
        float top = 0.f;
    };
    std::unordered_map<Control*, Pos> pos_;
};

} // namespace xgui
