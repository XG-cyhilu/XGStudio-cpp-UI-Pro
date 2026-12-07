# 控件横向规格

控件是一个一个做的，做法容易走样：同样一个 hover，按钮是 150ms 淡入，导航是硬切；
同样一个禁用，有的控件自己判 `HasState(Disabled)`，有的根本不判。
这份文档把"所有控件都该长一样的那部分"钉死，并记录每个控件当前的达标情况。

改任何控件之前先看这里，别再造第二套规则。

## 1. 交互状态

状态位在 `ControlState`，可以并存。判定顺序固定：

| 状态 | 规则 | 落点 |
| --- | --- | --- |
| Disabled | 最高优先级。不吃指针、不吃键盘激活、不参与 Tab、光标退回箭头、视觉降级 | 宿主按 `Control::AcceptsPointer()` 过滤；控件自己在 `OnPointerXxx` / `OnActivate` 首行判 `Disabled()` |
| Pressed | 次于 Disabled，压过 Hovered | 吃 `PressT()` |
| Hovered | 进入控件淡入、离开淡出 | 吃 `HoverT()` |
| Focused | 只在键盘导航进来时画焦点环（`FocusVisible()`） | `Control::DrawFocusRing()` |
| Checked / Selected / Expanded | 由控件语义决定，和上面几个正交 | 各自字段 |

**悬停不许硬切。** `Control` 已经维护 `HoverT()` / `PressT()` 两个 0..1 的连续量
（150ms / 90ms，Fluent 的 decelerateMid），绘制时拿去做 `Mix` 或乘 alpha。
只有"同一控件内换行/换项"才允许立刻跟手，因为那是位置变化，不是出现/消失。

**禁用不许各写一遍。** 宿主命中时用 `AcceptsPointer()` 一次过滤掉；
控件的指针回调再兜一道，防止浮层、虚拟列表这类不走主命中的路径漏进来。

## 2. 绘制约定

- 圆角：控件自己的 `radius_` 走 token，再经 `EffectiveRadius()` 收口（胶囊形要收敛到半高）。
- 描边：一律 1px，颜色走 `stroke.subtle` 一系；带底边的按钮按下时底边收回 8%。
  1px 的吸附在 `Renderer::ExecuteCmds` 统一做（`StrokeRound` 按像素中心、
  线状 `FillRect` 按像素边界、`Line` 吸到 `.5`），控件里不要再各写一遍。
- 焦点环：`rect_.Inflate(2)` + 2px 单环，颜色 `focusRing`（没有就回落 `text.primary`）。
- 文字：一律 `detail::CenterY()` 垂直居中，宽度给实测 `TextBounds().w`，别用 `1e6`。
- 禁用前景：`text.disabled`，缺省 `detail::DisabledForeground(dark)`。
  注意 `#BDBDBD` 只适合浅色底，深色下要用 `#5C5C5C` 一档。

## 3. 体检（2026-12-07）

只列真正参与交互的控件。"—"表示这项对它不适用。

| 控件 | 禁用拦截 | 悬停淡入 | 焦点环 | 手型光标 |
| --- | --- | --- | --- | --- |
| Button / ToggleButton / RepeatButton | 有 | 有 | 有 | 有 |
| DropDownButton / SplitButton / ToggleSplitButton | 有 | 有（2026-12-07 补，两段交叉淡变） | 有 | 有 |
| AppBarButton 系列 | 有 | 有 | 有 | 有 |
| Checkbox / Radio / Switch | 有 | 有 | 有 | 有 |
| Input / NumberBox / 各 Picker / ComboBox | 有 | 有 | 有 | 有 |
| Slider | 有 | 有 | 有 | 有 |
| Link | 有 | 有 | 有 | 有 |
| Nav | 有 | 有（2026-12-07 补） | 有（选中行） | 有 |
| Tag | 有 | 有（2026-12-07 补） | — | 有 |
| Expander | 有（2026-12-07 补） | 有（2026-12-07 补） | 有（2026-12-07 补） | 有 |
| BreadcrumbBar | 有（2026-12-07 补） | 有（2026-12-07 补） | 有（2026-12-07 补） | 有 |
| SelectorBar | 有（2026-12-07 补） | 有（2026-12-07 补） | 有（2026-12-07 补） | 有 |
| Menu / MenuFlyout 项 | 有 | 有（2026-12-07 补，整块淡入 / 换项瞬切） | 由宿主给 | 有 |
| VirtualList / VirtualStack 行 | 有 | 硬切 | — | 有 |
| ScrollView 滚动条 | — | 有 | — | 有 |
| TitleBar 三系统键 / 返回键 | 有 | 有（关闭键红色只跟悬停，按下再深一档） | — | 有 |
| PagerControl / PipsPager | 有 | 有 | 有 | 有 |
| MenuBar | 有 | 有（开着时横移换菜单） | 有 | 有 |
| TabView 标签 | 有 | 有（叉位只在选中/悬停占宽） | 有 | 有 |
| CommandBarFlyout | 有 | 有 | 有 | 有 |

## 4. 还没做

- VirtualList / VirtualStack 的行悬停还是硬切（12,000 行的列表里逐行挂 Motion 不划算，
  要做的话按"当前指针那一行单独一条 Motion"做）。行高亮在 Windows 上本来就接近瞬切，优先级低。
- 无障碍只有元数据，`name` 大多没填，UIA Provider 也没接。
