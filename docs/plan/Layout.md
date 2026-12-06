# 父子布局：Panel 与四个面板

> 之前库里没有"父子布局"这一层：每个容器自己量、自己摆，谁也不能嵌谁。
> 这一层现在叫 `Panel`，`StackPanel` / `Grid` / `WrapPanel` / `Canvas` 都从它继承。

## 1. Panel 的三条约定

`include/xgui/Panel.h`、`src/Panel.cpp`。它不是控件，是所有容器共用的地基。

**一、子控件归容器所有。** `panel->AddChild(c)` 之后 `c` 的生死由容器负责，容器析构时
一起 delete。要挪走用 `DetachChild`（只摘不删），要删用 `RemoveAndDelete`。

**二、坐标是绝对坐标。** 和 `ScrollView`、画廊、`VirtualStack` 一致：`Arrange` 时把
自己的内容区原点加上去，不引入相对坐标。好处是滚动平移、脏区、命中测试全都不用改。

**三、主题是整棵树灌的。** 容器多半是"先组装、后挂主题"——卡片拼好了才 `AddChild`
到页面上。所以 `Panel::AttachTheme` 会递归给整棵树挂；`AddChild` 那一刻父已有主题的话
也整棵灌一遍；再不行 `OnStyleChanged` 兜底补没挂的。

这三条之外，基类还负责：递归 `Measure/Arrange/Paint`、`DamageBounds` 取并集、
`Tick` 连 `TickAnimation` 一起推、指针事件往最内层命中控件转发（`HitChild` 会一层层
往里钻，嵌套面板也对）。

子类只实现两个函数：

```cpp
Size MeasureCore(const Size& available, Renderer* renderer);  // available 已扣 padding
void ArrangeCore(const Rect& inner);                          // inner 已扣 padding
// 要画背景（卡片底、网格线）就再实现 PaintCore
```

## 2. 四个面板

| 容器 | 语义 | 关键接口 |
| --- | --- | --- |
| `StackPanel` | 一维排布，主轴一个接一个 | `SetOrientation` / `SetGap` / `SetChildFixedMain` / `SetChildCrossCenter` |
| `Grid` | 行列轨道 + 跨行跨列 | `SetColumns("auto,*,84")` / `SetRows(...)` / `SetCell(c,r,c,rs,cs)` / `SetCellStretch` |
| `WrapPanel` | 自动换行，行高取行内最高 | `SetGap(h,v)` / `SetOrientation` / `SetItemWidth` |
| `Canvas` | 绝对定位 | `SetPosition(c,x,y)` |

`StackPanel` 交叉轴的语义：垂直排列时宽度撑满（列表项都是整行），水平排列时高度由最高
的子控件决定、矮的自己贴顶或居中。

### Grid 的轨道

```
"auto,*,84"      auto 看内容 / 星按权重分剩余 / 84 是固定 DIP
"*,2*,auto"      `*` 等于 `1*`
```

算法顺序：pixel 先占死 → auto 取该轨道里子控件的期望（跨多轨的不参与）→ 剩下的给星
按权重分。可用宽是"无限"（`>= 1e5`）时星轨道退化成按内容走，否则会被那个大数撑爆。

`SetCellStretch(c, false)` 让子控件按自己的期望尺寸摆在格子左上——按钮、标签这类不该
被拉成整行宽。默认是 true（XAML 的 Stretch）。

## 3. 自检

`tools/layoutcheck.cpp` → `XGUILayoutCheck`，不建窗口，45 条断言：

```powershell
cd .build; .\XGUILayoutCheck.exe     # layout check: 45 pass, 0 fail
```

覆盖：空容器、垂直/水平 StackPanel 的尺寸与位置、padding 只作用于内容区、Grid 三档轨道
与跨列、星轨道平分、WrapPanel 换行行高、Canvas 右下角尺寸与原点偏移、嵌套（Grid 里放
StackPanel）时坐标逐层相加、深层命中。最后出一张 `layout.png` 供肉眼确认。

画廊第 6 页（索引 5）是这四个容器的对照页。

## 4. 踩过的坑

1. **主题后挂，里面全是黑的。** 卡片先 `new StackPanel()`、往里 `AddChild` 按钮，再
   `root->AddChild(card)`。那一刻按钮挂到的是空主题，画出来是纯黑块。修法见 §1 第三条。
2. **auto 行高必须用"目标宽度"重量一次。** 换行容器在无限宽下只排一行，直接拿这个
   高度当行高，摆出来后内容会溢出到下一行。`Grid::MeasureCore` 因此是两遍：先量宽度
   解列，再按列宽重量解行。
3. **`Size` 没有 `(w,h)` 构造函数**，只有聚合初始化，写 `Size{ w, h }`。
4. **`ArrangeCore` 拿到的是 `Rect` 不是 `Size`**，转一下再往下传。
5. 跨列子控件不参与 auto 列宽计算（只按起始列算），混合 auto + star 时会差一点。
   真要精确就得做"约束求解"，这一版先不摊这个复杂度。

## 5. 还没做

- `RelativePanel`（相对约束）、`VariableSizedWrapGrid`（跨格）、`Viewbox`（等比缩放，
  需要绘制期缩放 + 命中反算）、`LayoutPanel`（自定义测量委托）。
- 子控件的 `HorizontalAlignment / VerticalAlignment`（现在只有 Grid 的 `SetCellStretch`
  一个开关，够用但不是通用机制）。
- `Grid` 的 `MinWidth/MaxWidth` 与轨道自动测量（Auto 与星混合的精确分摊）。
