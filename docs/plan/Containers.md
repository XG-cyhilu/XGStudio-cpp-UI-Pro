# 容器：ScrollView 与 VirtualList

2026-12-05。第 6 页「列表与滚动」落地。

## 1. 为什么先做这两个

组的顺序原本是 F（布局面板）→ I（集合视图）。但这一层的瓶颈不在"怎么排版"，
而在**内容比视口长的时候怎么办**：画廊自己是扁平控件列表 + 宿主手工平移
（`g.baseRects` + `ApplyScroll`），控件数量必须等于内容数量。一万行就得要
一万个控件、一万次 Measure/Arrange。

所以先把"容器"这一层补上，只做两件事：

- **ScrollView**：一个内容子控件，视口裁切 + 平移 + 滚动条。控制"看得见哪一段"。
- **VirtualList**：数据驱动，只维护视口内那几行的对象。控制"存在几个对象"。

两者都不要求改控件树的递归布局——`Arrange` 仍然由调用者直接给矩形，
ScrollView 负责把这块矩形再往下发给内容。等 `Layout` 抽象落地，这两个
控件不用改。

## 2. ScrollView

### 2.1 几何

- 视口矩形就是自己的 `rect_`。内容排到 `(r.x, r.y, r.w, contentH)`，
  内容坐标系的 y 从 `r.y` 起算，不归零。
- `contentH` 由 `Measure` 得到：`content_->Measure(Size{w, 1e6f})`。
  给无限高、宽度给死，内容自己决定多长。
- 绘制：`PushClip(rect_)` → `PushTranslate(0, -offset_)` → 画内容 → `Pop`。
- 反向映射：`ToContent(p) = p + (0, offset_)`，所有指针事件先反投影再转发。

### 2.2 滚动与手感

- `Offset()` 是实际值，`target_` 是目标值，`Tick` 用 `1 - exp(-dt/tau)` 追，
  `tau = 55ms`。和画廊自己的 72dip/格 统一，滚轮一格 `kWheelStep = 72`。
- 关闭平滑不需要额外开关：`ScrollTo` 直接落位，`ScrollToSmooth` 追。

### 2.3 滚动条

Fluent 的滚动条**浮在内容上**，不占内容宽度：

| 状态 | 宽 | 颜色 |
| --- | --- | --- |
| 静止 | 2px | `scrollbar.thumb`（再乘 60% 不透明度） |
| 悬停/拖动 | 8px | `scrollbar.thumb.hover`，并露出上下箭头 |

- 宽度靠 `fade_` 在 2 与 8 之间插值，颜色也随 `fade_` 混合，所以是"变粗变深"
  而不是"换一根"。
- 展开态（`fade_ > 0.5`）在 track 上下各让出 12px 画两颗箭头（`ArrowRectV`），
  thumb 只在中间那段走；点箭头按 64 DIP 步进，点轨道空白翻一页（`±rect_.h`）。
- 静止不隐藏：Fluent 2 的 ScrollBar 常驻一根细条，彻底藏掉会让人怀疑这页
  到底能不能滚。
- thumb 高 `max(32, track.h * viewH / contentH)`，位置按 `offset/maxOffset` 线性。
- 点轨道翻一页（`±rect_.h`），拖 thumb 按比例映射。
- 内容不超出时整条不出现，`MaxOffset() == 0` 时也不吃滚轮。

### 2.4 卡片底

`SetCard(true)` 在视口下面垫一层 `surface.overlay` + 1px `stroke.subtle`，
圆角 8。ListView 需要一个可见边界；整页滚动容器不要开。

这里踩过一次：一开始用 `surface.card`，深色下整块变白板——因为演示目录的
`theme.xml` 会把 `card` 钉成 `#FFFFFF`（xml 覆盖预设包）。容器底色应该跟
"浮在背景上的一层"走，用 `overlay` 语义也对。

### 2.5 事件

`OnPointerDown/Move/Up` 先判滚动条，命中就自己处理，否则 `ToContent` 后
转发给内容。`OnPointerLeave` 同时收自己的 hover 态和内容的 hover 态——
这一步是新加的 `Control::OnPointerLeave()`，没有它滚出去的行会留着灰底。

## 3. VirtualList

### 3.1 契约

列表不认识数据结构，只要三个回调：

```cpp
list->SetItemCount(12000);
list->SetRowHeight(56.f);
list->SetTitleProvider([](int i) { return L"…"; });
list->SetSubtitleProvider([](int i) { return L"…"; });   // 可空
list->SetNumberProvider([](int i) { return L"…"; });     // 可空，右对齐
```

`Measure` 返回 `count * rowHeight`，ScrollView 拿它当内容高度。

### 3.2 可见区间

列表通过 `Parent()` 反查 ScrollView，取 `ViewportInContent()`，与自己的
`rect_` 求交，得到真正可见的那一段，再折算成行号：

```
first = floor((vis.y - rect_.y) / rowH)
last  = ceil ((vis.B() - rect_.y) / rowH)
```

`first/last` 各留一点余量（槽位多预留 2 个），保证滚动中不会出现空行。

### 3.3 槽位池

- `slots_` 长度按视口高度定：`ceil(viewH/rowH) + 3`，不再增长。
- `SlotFor(index)`：命中就返回；否则找 `index == -1` 的空槽；全满则回收
  离当前行最远的那个。
- 槽位里缓存 `title/sub/sub num` 三个文本句柄，滚出视口不销毁，下一个
  进来的行改写 index 与句柄。
- `LiveRows()` 暴露实例数，`LastFirst()/LastLast()` 暴露绘制区间，画廊右侧
  实时显示，用来验收"滚到第 12,000 行，实例数还是 8"。

### 3.4 文本句柄的代（epoch）

`Renderer::AddText` 的缓存到 2048 条会**整体清空**，句柄号从头再发一遍。
控件如果缓存了旧句柄，会指到别人的字符串上——不崩，画错，最难查。

所以 `Renderer` 加了 `TextEpoch()`，清缓存时自增；`VirtualList` 每帧比对，
发现变了就把所有槽位重置。带缓存文本句柄的控件都应该这么做（IconGrid
目前没做，因为它的数据量到不了 2048 条）。

## 4. 两层滚动怎么共存

画廊整页自己会滚（`g.scrollPath`），第 6 页里的列表也要滚，于是有两层。

- 滚轮：`WM_MOUSEWHEEL` 先问 `HitAt(p)` 的控件 `OnWheel`，被吃掉就到此为止；
  没人吃才落到页面滚动。所以指针在列表上时只有列表动，在空白处页面动。
- 指针：列表命中的是 ScrollView（它自己在 `g.all` 里），由它反投影给列表；
  VirtualList 不进 `g.all`，宿主不会单独命中它。
- 坐标：ScrollView 的 `rect_` 会随页面滚动改变，它内部再按自己的 `offset_`
  平移，两者天然叠加，不需要额外补偿。

## 5. VirtualStack：整页就是一个虚拟列表

`VirtualList` 的每一项是"几段文本"，自己画；`VirtualStack` 的每一项是
**一棵真控件树**——按钮、复选框、卡片、甚至再套一个滚动列表。区别只在
粒度，回收的思想一样。

### 5.1 三个回调

```cpp
vs->SetItemCount(60);
vs->SetCreator ([](int i) { return MakeBlock(i % 5); });   // 第一次进场才跑
vs->SetBinder  ([](int i, Control* c) { BindBlock(i, c); }); // 复用/新建都要跑
vs->SetReleaser([](int i, Control* c) { /* 清旧数据，可空 */ });
vs->SetKindProvider([](int i) { return i % 5; });            // 同种才能互借
vs->SetHeightProvider([](int i, float w) { return 160.f; }); // 没量过时的估值
```

- **一件多型**：块的高度、结构都不同，所以 `kind` 相同的实例才会互相复用，
  池子按 kind 分组。否则按钮卡片可能被回收成嵌套列表。
- **创作只跑一次**：`Creator` 只在池里没有合适的实例时执行；之后滚回来
  都是 `Binder` 改数据。

### 5.2 变高与偏移

高度是量出来的，不是给的：每项 `Measure` 一次，写进 `heights_[i]`（`-1`
表示还没量过，用 `HeightProvider` 估）。`prefix_[i]` 是前 i 项的累计高度
（含 gap），滚动偏移换算成"第几项、项内多少像素"就是一次二分。

- `IndexAtY(y)` 在 `prefix_` 上二分。
- 实测高度和估值不同 → 重算前缀和 → 通过 `ScrollView::SetContentHeight`
  立刻同步滚动条与可滚范围（不走 `Measure`，避免在绘制途中重量整棵树）。
- 已知局限：**往上滚**时，上方未量过的项进场会修正累计高度，当前偏移不会
  自动补偿，会看到一次小幅跳动。向下滚不会（上方都量过了）。

### 5.3 回收与生命周期

- `instances_` 记录所有创建过的实例，`owned_` 持有它们，析构链是
  `ScrollView → VirtualStack → item`。
- 出视口：`Releaser` → `RemoveChild` → 进池（不清数据，等 `Binder` 覆盖）。
- 进视口：先按 kind 从池里借，借不到才 `Creator`。
- `LiveCount()` 是实例总数（含池），`PoolCount()` 是池里的数量，`LastVisible()`
  是绘制区间——画廊右侧的读数就是这三个。

### 5.4 指针与动画

item 里的按钮要能点，靠的是**逐层转发**：

- `VirtualStack` 找命中的 item → `StackPanel` 找命中的子控件 → `Button`。
  每层负责给直接子控件设 `Hovered` / `Pressed`，并在 `OnPointerUp` 里
  调 `OnActivate()`。
- `Tick` 也要逐层转发：复选框的打勾动画、嵌套滚动容器的平滑跟随都不在
  宿主的遍历表里，没人推就永远停在第一帧。
- 滚轮：`ScrollView::OnWheel` 先问内容，内容再往下问。所以嵌套列表
  自己滚到头，才把滚轮交还给外层。

### 5.5 StackPanel

`VirtualStack` 的 item 往往是"标题 + 说明 + 一行按钮"，没有布局容器就只能
给每种组合写一个专用 `Control`。所以顺手把组 F 的 `StackPanel` 做了：

- 垂直/水平、固定 gap、`Insets` 内边距、`SetCard()` 圆角底。
- 子控件坐标是**绝对坐标**（和全库一致），`Arrange` 时把父原点加上去。
- `Arrange` 不再重新量字（没有 Renderer 量不准），用 `Measure` 存下来的
  `desired_`。
- 拥有子控件（析构时 delete）。它是"当场拼装界面"用的，子控件没有别的主人。
- 水平方向的 `Measure` **必须返回自身内容高**，不能把调用方给的 `1e6`
  原样还回去——还回去父容器会以为这一行有无限高，整块被撑爆（踩过）。

## 6. SectionPage：把一页描述成 section 数组

`SectionPage` = `ScrollView` + `VirtualStack`。整页内容写成 `Entry` 数组，
滚出视口的节连控件都不存在。

```cpp
auto* page = Add(new SectionPage());
page->Arrange(Rect(L, 108.f, W, h));
g.pinned.push_back(page);          // 自己滚，不跟宿主的总滚动
page->SetSections({
    { L"段标题", L"段说明", 92.f, [] { return new Button(); } },
});
```

- 每节 = 标题 + 可选说明 + 一块内容。内容坐标从 (0,0) 起、宽度吃满可用宽、
  高度自己量，可以是任意控件树（一行按钮、一张卡片、再嵌一个列表）。
- 滑出视口的节进池，再滑回来会**重新跑一遍 build**。壳（`SectionBlock`）复用，
  内容不保留状态：按钮文本、复选框的勾都会复位。需要跨回收保持的状态要放在
  `build` 外面（画廊 RepeatButton 用 `shared_ptr<int>` 就是这个原因）。
- `Entry::estimate` 只影响未实测前的排布与滚动条长度，进场后立刻被实测高替换，
  前缀和会重算并把新高度推给 `ScrollView`。
- 段内控件用 `new` 而不是画廊的 `Add()`：它们不能进 `g.all`，否则会被宿主
  当成整页控件再摆一次（见坑 6）。
- 迁移成本就是"把 `Section(...) + y 累加` 拆成数组"。第 2 页按钮家族是样板，
  8 段一条数组，段内用 `StackPanel` 横排。

自检：`XGUISectionProbe`（`tools/sectionprobe.cpp`）不建窗口，离屏画 40 段，
输出 `live=N first=A last=B`。40 段时 `live` 恒为 7-8；哪天它跟着段数一起长，
就是回收坏了。

## 7. token

浅色 / 深色两套都写在 `packs/fluent2/Pack.cpp`：

| 键 | 浅色 | 深色 |
| --- | --- | --- |
| `item.hover` | `#F5F5F5` | `#2E2E2E` |
| `item.selected` | `#F0F0F0` | `#292929` |
| `item.accent` | `#0F6CBD` | `#60CDFF` |
| `text.tertiary` | `#808080` | `#9A9A9A` |
| `scrollbar.thumb` | `#38000000` | `#40FFFFFF` |
| `scrollbar.thumb.hover` | `#5C000000` | `#66FFFFFF` |

注意 `item.selected` 在深色下比 `item.hover` **更暗**（`#292929` < `#2E2E2E`），
这是 Fluent 的规矩：选中是给底色"压下去"，不是提亮。

## 8. 坑

1. `far` 是 `windows.h` 里的宏。局部变量叫 `far` 会在 `size_t far = 0;` 处
   报 `C2513`，紧接着一串看不懂的语法错误。用 `victim`。
2. 文本句柄会重号（见 3.4）。凡缓存 `AddText` 返回值的地方都要比 `TextEpoch()`。
3. 控件类里不要自己算"出去"这件事：`OnPointerMove` 收不到离开，必须有
   `OnPointerLeave`。宿主的 `SetHovered` 换人时发一次，`WM_MOUSELEAVE`
   时发一次。
4. `ScrollView::Arrange` 用的是上一次 `Measure` 得到的 `contentH_`。内容
   高度会变的场景（动态追加行）必须重新 `Measure` 再 `Arrange`，否则
   `maxOffset` 停在旧值。
5. 深色下面板整块发白，先去看 `theme.xml` 有没有把这个键钉死。预设包
   优先级最低，xml 高于预设、代码高于 xml。容器底用 `surface.overlay` 绕开
   `surface.card` 的演示覆盖。
6. 画廊的 `Paint` 只遍历 `g.all`。滚动容器里的内容控件**不要**再进 `g.all`，
   否则会被画廊单独命中、单独平移一次（滚两次），而且 `HitAt` 会抢在
   容器前面。只交给 `g.owned` 管生命周期。
7. 深层控件的**主题要递归挂**。`SetContent` / `AddChild` 只挂根节点的话，
   item 里的按钮、复选框全是默认黑块（`OnStyleChanged` 从没跑过）。
   `VirtualStack` 用 `AttachDeep()` 递归挂。
8. 深层控件的**动画要逐层 Tick**。`StackPanel` / `VirtualStack` / `ScrollView`
   都要在 `Tick` 里推子控件，不然复选框的勾、嵌套列表的平滑滚动永远是第一帧。
9. 给组件起名避开宿主里的辅助函数名。`SectionPage` 里本来叫 `Section`，
   和画廊的 `Section(const wchar_t*)` 撞了：类型名优先于函数名，整个文件里
   所有 `Section(L"…")` 全部失效，报出来却是 `Popover::SetContent`、
   `std::find` 之类的无关错误。改叫 `Entry`。
10. `ScrollView::Arrange` 用的是上一次 `Measure` 的 `contentH_`。宿主习惯
   "先 Arrange 再 SetSections"，那一遍内容高还是 0，内层列表被摆成零高、
   `Viewport()` 为空，`live` 直接是 0。`SetSections` 末尾必须重新 Measure
   再 Arrange 一次。
11. `ScrollView::SetContent` 里的 `AttachTheme(GetTheme())` 发生在构造期，
   那时候宿主还没挂主题，拿到的是 `nullptr`。构造完再 `SetContent` 的子列表
   必须在宿主挂上主题后补一次（`SectionPage::SetSections` 里补了）。

## 9. 还没做

- 横向滚动（`scrollbar` 目前只有竖向）。
- 键盘导航（方向键换选中、Home/End、PageUp/PageDown）。
- 多选（Ctrl/Shift）与拖拽排序。
- `VirtualStack` 往上滚时的锚点补偿（见 5.2），现在只会小幅跳一下。
- `Grid` / `WrapPanel`：`StackPanel` 只解决了一维。
- 其余 9 页还没迁到 `SectionPage`，现在是"第 2 页新模型 + 其他页旧模型"并存。
  迁移顺序建议：设置页 -> 字段家族 -> 基础组件（页越长收益越大）。
- `SectionPage` 还没有"按节搜索/锚点定位"（`ScrollToSection` 只到项，不到段内）。
- `GridView` / `ItemsRepeater`：等 `Layout` 抽象，共用同一套槽位池。
- `ScrollView` 的滚动条自动隐藏：现在是"悬停出现、离开消失"，Fluent 还有
  "滚完 3 秒自动淡出"，需要宿主级计时器。
