// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/components/Panels.h"

#include "xgui/Renderer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace xgui {

// ============================ Grid ============================

Grid::Grid() : Panel("grid") {}

std::vector<Grid::Track> Grid::Parse(const std::string& spec) {
    std::vector<Track> out;
    std::string cur;
    auto flush = [&] {
        // 去掉空白
        std::string t;
        for (char ch : cur)
            if (!std::isspace((unsigned char)ch)) t.push_back(ch);
        cur.clear();
        if (t.empty()) return;
        Track tr;
        if (t.back() == '*') {
            tr.kind = TrackKind::Star;
            std::string num = t.substr(0, t.size() - 1);
            tr.value = num.empty() ? 1.f : (float)std::atof(num.c_str());
            if (tr.value <= 0.f) tr.value = 1.f;
        } else if (t == "auto" || t == "Auto" || t == "AUTO") {
            tr.kind = TrackKind::Auto;
            tr.value = 0.f;
        } else {
            tr.kind = TrackKind::Pixel;
            tr.value = (float)std::atof(t.c_str());
            if (tr.value < 0.f) tr.value = 0.f;
        }
        out.push_back(tr);
    };
    for (char ch : spec) {
        if (ch == ',') flush();
        else cur.push_back(ch);
    }
    flush();
    if (out.empty()) out.push_back(Track{ TrackKind::Auto, 0.f, 0.f });
    return out;
}

void Grid::SetColumns(const std::string& spec) {
    cols_ = Parse(spec);
    Invalidate();
}

void Grid::SetRows(const std::string& spec) {
    rows_ = Parse(spec);
    Invalidate();
}

void Grid::SetCell(Control* c, int row, int col, int rowSpan, int colSpan) {
    if (!c) return;
    Cell cell;
    cell.row = (std::max)(0, row);
    cell.col = (std::max)(0, col);
    cell.rowSpan = (std::max)(1, rowSpan);
    cell.colSpan = (std::max)(1, colSpan);
    cells_[c] = cell;

    // 子控件落在未声明的行列上：自动把轨道补齐，省得调用方先数格子
    if (cell.row + cell.rowSpan > (int)rows_.size())
        rows_.resize((size_t)(cell.row + cell.rowSpan), Track{ TrackKind::Auto, 0.f, 0.f });
    if (cell.col + cell.colSpan > (int)cols_.size())
        cols_.resize((size_t)(cell.col + cell.colSpan), Track{ TrackKind::Auto, 0.f, 0.f });
    Invalidate();
}

void Grid::SolveAxis(std::vector<Track>& tracks, float available, bool horizontal) {
    if (tracks.empty()) return;
    const float gap = horizontal ? gapH_ : gapV_;
    const float gaps = gap * (float)(tracks.size() - 1);
    // available 可能是 1e6（调用方给"无限"）：这时候星轨道退化成按内容走，
    // 不然整页会被这一个大数撑爆
    const bool bounded = available < 1e5f;

    float used = 0.f;
    for (auto& t : tracks) {
        if (t.kind == TrackKind::Pixel) {
            t.actual = t.value;
            used += t.actual;
        } else {
            t.actual = 0.f;
        }
    }

    // auto：取落在该轨道里的子控件需求（跨多轨的不算，见头文件说明）
    for (const auto& kv : cells_) {
        Control* c = kv.first;
        const Cell& cell = kv.second;
        const Size d = DesiredOf(c);
        const int idx = horizontal ? cell.col : cell.row;
        const int span = horizontal ? cell.colSpan : cell.rowSpan;
        if (span != 1) continue;
        if (idx < 0 || idx >= (int)tracks.size()) continue;
        Track& t = tracks[(size_t)idx];
        if (t.kind != TrackKind::Auto) continue;
        t.actual = (std::max)(t.actual, horizontal ? d.w : d.h);
    }
    for (auto& t : tracks)
        if (t.kind == TrackKind::Auto) used += t.actual;

    // star：分剩余
    float weightSum = 0.f;
    for (auto& t : tracks)
        if (t.kind == TrackKind::Star) weightSum += t.value;
    float rest = bounded ? (available - used - gaps) : 0.f;
    if (rest < 0.f) rest = 0.f;
    for (auto& t : tracks) {
        if (t.kind != TrackKind::Star) continue;
        // 无限可用宽时星轨道按内容需求走（退化成 auto），否则给 0 会整块看不见
        t.actual = bounded ? rest * (t.value / weightSum) : 0.f;
        used += t.actual;
    }
    if (!bounded) {
        for (const auto& kv : cells_) {
            Control* c = kv.first;
            const Cell& cell = kv.second;
            const Size d = DesiredOf(c);
            const int idx = horizontal ? cell.col : cell.row;
            const int span = horizontal ? cell.colSpan : cell.rowSpan;
            if (span != 1) continue;
            if (idx < 0 || idx >= (int)tracks.size()) continue;
            Track& t = tracks[(size_t)idx];
            if (t.kind != TrackKind::Star) continue;
            t.actual = (std::max)(t.actual, horizontal ? d.w : d.h);
        }
    }
}

Size Grid::MeasureCore(const Size& available, Renderer* renderer) {
    // 第一遍：按无限空间量，拿到"内容想要多宽"，用来解 auto 列
    for (Control* c : Children()) ChildMeasure(c, Size{ 1e6f, 1e6f }, renderer);
    SolveAxis(cols_, available.w, true);

    // 第二遍：列宽已经知道，按子控件实际能占的宽度重新量一次。
    // 换行容器（WrapPanel / 多行 Text）在无限宽下只排一行，不重量的话
    // auto 行高会按一行算，摆出来内容就溢出到下一行去了。
    for (Control* c : Children()) {
        auto it = cells_.find(c);
        const int col = it != cells_.end() ? it->second.col : 0;
        const int span = it != cells_.end() ? it->second.colSpan : 1;
        float w = 0.f;
        for (int i = col; i < col + span && i < (int)cols_.size(); ++i)
            w += cols_[(size_t)i].actual + (i + 1 < col + span ? gapH_ : 0.f);
        if (w > 0.f) ChildMeasure(c, Size{ w, 1e6f }, renderer);
    }

    SolveAxis(rows_, available.h, false);

    float w = 0.f, h = 0.f;
    for (const auto& t : cols_) w += t.actual;
    for (const auto& t : rows_) h += t.actual;
    if (cols_.size() > 1) w += gapH_ * (float)(cols_.size() - 1);
    if (rows_.size() > 1) h += gapV_ * (float)(rows_.size() - 1);
    return Size{ w, h };
}

void Grid::ArrangeCore(const Rect& inner) {
    // Arrange 阶段可能换了个尺寸，轨道要按新尺寸重解一次（不再量子控件）
    SolveAxis(cols_, inner.w, true);
    SolveAxis(rows_, inner.h, false);

    std::vector<float> xs(cols_.size()), ys(rows_.size());
    float x = inner.x;
    for (size_t i = 0; i < cols_.size(); ++i) {
        xs[i] = x;
        x += cols_[i].actual + gapH_;
    }
    float y = inner.y;
    for (size_t i = 0; i < rows_.size(); ++i) {
        ys[i] = y;
        y += rows_[i].actual + gapV_;
    }

    for (Control* c : Children()) {
        auto it = cells_.find(c);
        Cell cell;
        if (it != cells_.end()) cell = it->second;
        const int r = (std::min)(cell.row, (int)rows_.size() - 1);
        const int col = (std::min)(cell.col, (int)cols_.size() - 1);
        if (r < 0 || col < 0) continue;

        // 跨行跨列：把跨过的轨道连同 gap 一起算进宽高
        float cw = 0.f, ch = 0.f;
        const int cEnd = (std::min)(col + cell.colSpan, (int)cols_.size());
        const int rEnd = (std::min)(r + cell.rowSpan, (int)rows_.size());
        for (int i = col; i < cEnd; ++i) cw += cols_[(size_t)i].actual + (i + 1 < cEnd ? gapH_ : 0.f);
        for (int i = r; i < rEnd; ++i) ch += rows_[(size_t)i].actual + (i + 1 < rEnd ? gapV_ : 0.f);
        if (noStretch_.count(c)) {
            // 按自己的期望尺寸摆在格子左上，别拉满
            const Size d = DesiredOf(c);
            cw = (std::min)(cw, (std::max)(0.f, d.w));
            ch = (std::min)(ch, (std::max)(0.f, d.h));
        }
        c->Arrange(Rect(xs[(size_t)col], ys[(size_t)r], cw, ch));
    }
}

// ============================ WrapPanel ============================

WrapPanel::WrapPanel() : Panel("wrappanel") {}

Size WrapPanel::MeasureCore(const Size& available, Renderer* renderer) {
    const auto& kids = Children();
    if (kids.empty()) return Size{};

    // 逐行排：行内累计，超了换行。这里只是量，真正的摆位在 ArrangeCore 里
    // 用同一套规则重走一遍（两处必须一致，不然量出来的高和摆出来的不一样）。
    bool horizontal = orient_ == Orientation::Horizontal;
    const float limit = horizontal ? available.w : available.h;
    const bool bounded = limit > 0.f && limit < 1e5f;

    float lineMain = 0.f;   // 当前行的主轴长度
    float lineCross = 0.f;  // 当前行的交叉轴最大
    float totalMain = 0.f;  // 主轴方向的占用（列数方向）
    float totalCross = 0.f; // 交叉轴方向的占用（行数方向）
    int count = 0;

    for (Control* c : kids) {
        Size s = ChildMeasure(c, Size{ 1e6f, 1e6f }, renderer);
        if (itemW_ > 0.f && horizontal) s.w = itemW_;
        const float w = (std::max)(0.f, s.w);
        const float h = (std::max)(0.f, s.h);
        const float mainSize = horizontal ? w : h;
        const float crossSize = horizontal ? h : w;

        if (bounded && count > 0 && lineMain + gapH_ + mainSize > limit) {
            totalCross += lineCross + gapV_;
            totalMain = (std::max)(totalMain, lineMain);
            lineMain = 0.f;
            lineCross = 0.f;
            count = 0;
        }
        lineMain += (count > 0 ? gapH_ : 0.f) + mainSize;
        lineCross = (std::max)(lineCross, crossSize);
        ++count;
    }
    totalCross += lineCross;
    totalMain = (std::max)(totalMain, lineMain);

    return horizontal ? Size{ totalMain, totalCross } : Size{ totalCross, totalMain };
}

void WrapPanel::ArrangeCore(const Rect& inner) {
    const bool horizontal = orient_ == Orientation::Horizontal;
    const float limit = horizontal ? inner.w : inner.h;
    const bool bounded = limit > 0.f && limit < 1e5f;

    float mainPos = horizontal ? inner.x : inner.y;   // 当前行内的推进
    float crossPos = horizontal ? inner.y : inner.x;  // 当前行的起点
    float lineCross = 0.f;
    int count = 0;

    for (Control* c : Children()) {
        Size s = DesiredOf(c);
        if (s.w <= 0.f && s.h <= 0.f) s = c->Measure(Size{ 1e6f, 1e6f }, nullptr);
        if (itemW_ > 0.f && horizontal) s.w = itemW_;
        const float w = (std::max)(0.f, s.w);
        const float h = (std::max)(0.f, s.h);
        const float mainSize = horizontal ? w : h;
        const float crossSize = horizontal ? h : w;

        if (bounded && count > 0 && (mainPos - (horizontal ? inner.x : inner.y)) + gapH_ + mainSize > limit) {
            crossPos += lineCross + gapV_;
            mainPos = horizontal ? inner.x : inner.y;
            lineCross = 0.f;
            count = 0;
        }
        if (count > 0) mainPos += gapH_;
        if (horizontal) c->Arrange(Rect(mainPos, crossPos, w, h));
        else c->Arrange(Rect(crossPos, mainPos, w, h));
        mainPos += mainSize;
        lineCross = (std::max)(lineCross, crossSize);
        ++count;
    }
}

// ============================ Canvas ============================

Canvas::Canvas() : Panel("canvas") {}

void Canvas::SetPosition(Control* c, float left, float top) {
    if (!c) return;
    pos_[c] = Pos{ left, top };
    Invalidate();
}

void Canvas::SetLeft(Control* c, float v) {
    if (!c) return;
    pos_[c].left = v;
    Invalidate();
}

void Canvas::SetTop(Control* c, float v) {
    if (!c) return;
    pos_[c].top = v;
    Invalidate();
}

float Canvas::LeftOf(Control* c) const {
    auto it = pos_.find(c);
    return it != pos_.end() ? it->second.left : 0.f;
}

float Canvas::TopOf(Control* c) const {
    auto it = pos_.find(c);
    return it != pos_.end() ? it->second.top : 0.f;
}

Size Canvas::MeasureCore(const Size& available, Renderer* renderer) {
    (void)available;
    float w = 0.f, h = 0.f;
    for (Control* c : Children()) {
        const Size s = ChildMeasure(c, Size{ 1e6f, 1e6f }, renderer);
        w = (std::max)(w, LeftOf(c) + s.w);
        h = (std::max)(h, TopOf(c) + s.h);
    }
    return Size{ w, h };
}

void Canvas::ArrangeCore(const Rect& inner) {
    for (Control* c : Children()) {
        Size s = DesiredOf(c);
        if (s.w <= 0.f && s.h <= 0.f) s = c->Measure(Size{ 1e6f, 1e6f }, nullptr);
        c->Arrange(Rect(inner.x + LeftOf(c), inner.y + TopOf(c), s.w, s.h));
    }
}

} // namespace xgui
