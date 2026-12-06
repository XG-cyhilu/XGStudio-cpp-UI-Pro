# 父子布局：Panel 与六个面板

> 之前库里没有"父子布局"这一层：每个容器自己量、自己摆，谁也不能嵌谁。
> 这一层现在叫 `Panel`，`StackPanel` / `Grid` / `WrapPanel` / `Canvas` /
> `MasonryPanel` / `FlexPanel` 都从它继承。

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

## 2. 六个面板

| 容器 | 语义 | 关键接口 |
| --- | --- | --- |
| `StackPanel` | 一维排布，主轴一个接一个 | `SetOrientation` / `SetGap` / `SetChildFixedMain` / `SetChildCrossCenter` |
| `Grid` | 行列轨道 + 跨行跨列 | `SetColumns("auto,*,84")` / `SetRows(...)` / `SetCell(c,r,c,rs,cs)` / `SetCellStretch` |
| `WrapPanel` | 自动换行，行高取行内最高 | `SetGap(h,v)` / `SetOrientation` / `SetItemWidth` |
| `Canvas` | 绝对定位 | `SetPosition(c,x,y)` |
| `MasonryPanel` | 瀑布流，最矮列优先 | `SetColumns(n)` / `SetColumnWidth(w)` / `SetGap(h,v)` |
| `FlexPanel` | 弹性盒（grow / justify / wrap） | `SetDirection` / `SetWrap` / `SetJustify` / `SetAlign` / `SetGrow(c,g)` / `SetBasis(c,v)` |

`Panel` 基类还带 `SetCard(on, radius)`：圆角底 + 1px 描边，画在子控件之前。
`StackPanel` 有自己的同名实现（多一个 radius 参数的历史包袱），行为一致。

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

### Masonry 的列高

列宽三选一：`SetColumnWidth` 给死 → 按列宽算能放几列；只给 `SetColumns(n)` → 宽度
均分；都不给 → 按 220 DIP 一列估算。每个子控件按列宽量一次，塞进当前最矮的那一列，
列高只增不减。`MeasureCore` 与 `ArrangeCore` 走同一套塞法，所以量出来的高度就是摆出来
的高度。

### Flex 的语义边界

只做日常够用的部分：`grow` 按权重分主轴剩余、`basis` 顶掉主轴期望尺寸、`justify` 管
主轴对齐（Start / Center / End / SpaceBetween / SpaceAround）、`align` 管交叉轴
（Start / Center / End / Stretch）、`wrap` 按可用主轴宽度切行。

**没有 shrink**：内容超了就是超了，要么换行要么裁。交叉轴的 `Stretch` 会让一行里的所
有项撑到该行最高——这是 CSS 的默认行为，按钮这种要给 `Align::Center` 才不被拉高。

主轴尺寸取自控件自己的 `Measure` 结果（CSS 的 `width: auto` = max-content），所以里面
放会自动换行的 `Text` 时，要自己给 `SetBasis` 一个明确宽度，否则它永远只排一行。

## 3. 自检

`tools/layoutcheck.cpp` → `XGUILayoutCheck`，不建窗口，71 条断言：

```powershell
cd .build; .\XGUILayoutCheck.exe     # layout check: 71 pass, 0 fail
```

覆盖：空容器、垂直/水平 StackPanel 的尺寸与位置、padding 只作用于内容区、Grid 三档轨道
与跨列、星轨道平分、WrapPanel 换行行高、Canvas 右下角尺寸与原点偏移、Flex 居中/grow/
换行三组、Masonry 最矮列与列宽均分、嵌套（Grid 里放 StackPanel）时坐标逐层相加、深层
命中。最后出一张 `layout.png` 供肉眼确认。

画廊第 6 页（索引 5）是这六个容器 + 横向滚动容器的对照页。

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
6. **脏区剔除把滚动内容的下半截整段吃掉。** 性能优化时给 `ExecuteCmds` 加了"命令包围盒
   不和脏区相交就跳过"，但命令里存的是**内容坐标**——滚动容器在外面套了一层
   `PushTranslate`，长页面下半截的 y 上千，直接和窗口脏区比就判成"窗口外"，滚到底一片
   空白。修法：剔除循环跟着变换栈累加平移量，按变换后的包围盒判交。`PrebakeShadows`
   同样的坑一起修了。回归断言在 `XGUIRenderCheck`（`cull after translate`）。
7. **同一条命的另一个表现：Masonry 卡只画出前六个。** 卡片在内容里排到 y 894，被上面
   那条剔除规则判成窗口外——页面上看到的是"卡片下半截消失"，而不是报错。

## 5. 滚动容器的轴

`ScrollView` 现在支持三档轴（`ScrollAxis::Y / X / Both`，默认 Y）：

```cpp
sv->SetAxis(ScrollAxis::X);   // 内容给死高度，宽度交给内容，横向滚
sv->ScrollToX(120.f); sv->ScrollByX(-72.f);
```

- 能滚的轴，`Measure` 时给内容无限尺寸让它自己长；不能滚的轴给死视口尺寸。
- 视口尺寸由 `SetFixedHeight` / `SetFixedWidth` 或可用空间决定。
- 两根条各自独立：悬停哪根亮哪根，拖哪根动哪根；同时出现时各自让出对方粗细，右下角
  留空，不叠成 L 形。
- 内容优先吃滚轮：内层能滚就内层先滚；纵向没得滚而横向有，滚轮直接转成横向。

## 6. 还没做

- `RelativePanel`（相对约束）、`VariableSizedWrapGrid`（跨格）、`Viewbox`（等比缩放，
  需要绘制期缩放 + 命中反算）、`LayoutPanel`（自定义测量委托）。
- 子控件的 `HorizontalAlignment / VerticalAlignment`（现在只有 Grid 的 `SetCellStretch`
  和 Flex 的 `SetAlign`，够用但不是通用机制）。
- `Grid` 的 `MinWidth/MaxWidth` 与轨道自动测量（Auto 与星混合的精确分摊）。
- `Flex` 的 shrink、`order`、`align-self`；`Masonry` 的列数自适应目前只按 220 估算。
