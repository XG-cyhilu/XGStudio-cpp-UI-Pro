# 控件清单（86 项）

状态：完成 / 部分 / 待做 / 已移除。每完成一项就在这里改状态。

## 组 A · 按钮与选择（1–18）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 1 | Button | 完成 | `Button` | 4 种外观（primary / secondary / subtle / transparent）、icon+text、禁用、焦点框 2px 外扩 |
| 2 | RepeatButton | 完成 | `RepeatButton` | 按住重复触发，间隔可配 |
| 3 | ToggleButton | 完成 | `ToggleButton` | checked 底色切换、取消高亮不弹 |
| 4 | DropDownButton | 完成 | `DropDownButton` | 点击出 Flyout、chevron 180° 贝塞尔翻转 |
| 5 | SplitButton | 完成 | `SplitButton` | 左右分区、分割线贯穿全高、两块各自状态 |
| 6 | ToggleSplitButton | 完成 | `ToggleSplitButton` | checked 主区变色，副区仍下拉 |
| 7 | CheckBox | 完成 | `Checkbox` | 三态（勾 / 横 / 空）、勾选描边动画 |
| 8 | RadioButton | 完成 | `Radio` | 组内互斥（同组只留一个）、圆点缩放 |
| 9 | HyperlinkButton | 完成 | `Link` | 下划线 hover 展开、访问态、内嵌图标 |
| 10 | AppBarButton | 完成 | — | 图标上标签下、紧凑尺寸 |
| 11 | AppBarToggleButton | 完成 | — | AppBarButton + checked |
| 12 | AppBarSeparator | 完成 | — | 1px 竖线 + 两侧留白 |
| 13 | Slider | 完成 | `Slider` | 拖动实时跟随、弹簧阻尼、吸附步进、方向键可调 |
| 14 | ProgressRing | 完成 | `Spinner` | 不确定态旋转（非匀速）、确定态弧长过渡、尺寸档 |
| 15 | ProgressBar | 完成 | — | 确定 / 不确定 / 暂停 / 错误 四态，Fluent 2 配色 |
| 16 | RatingControl | 已移除 | — | 用户判定"没啥用"，控件连同 token、演示一起删掉 |
| 17 | ToggleSwitch | 完成 | `Switch` | 滑块位移贝塞尔、on/off 文本位、按住拖动 |
| 18 | PersonPicture | 完成 | `Avatar` | 位图 / 缩写 / 图标三路源、在线小圆点、尺寸档 |

> **组 A 遗留（不影响"完成"，但要记着）**
> - AppBarButton 的**溢出折叠**没做：画廊里的命令条是固定宽度，没有真正的溢出场景，
>   等 CommandBar（#78）再做。
> - `Button` 的字号跟按钮尺寸走：高度相对 `minHeight` 放大（封顶 1.5 倍），放不下逐轮缩、
>   到底转省略号（`tools/btnprobe.cpp` 逐像素守这条）。`SplitButton` / `DropDownButton`
>   这些子类页脚自己画字，还没接这套。

## 组 B · 文本与输入（19–26）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 19 | TextBlock | 完成 | `Text` | Type Ramp 16 档（10–68）、字重、`SetEllipsis` 单行 CharacterEllipsis |
| 20 | TextBox | 完成 | `Input` | placeholder、清除按钮、字数计数、多行、IME 组字不抖、聚焦底部 accent 线 |
| 21 | PasswordBox | 完成 | `PasswordBox` | 显示/隐藏按钮、掩码字符 |
| 22 | NumberBox | 完成 | `NumberBox` | 上下 spin、上下键步进、无效值回弹、格式串 |
| 23 | IconElement | 完成 | `Icon` | 16/20/24/32 四档、实心/描边切换、按字形 ink 居中 |
| 24 | Iconography | 完成 | 画廊第 8 页 | 10296 个图标分页浏览、按名字筛、点击复制 |
| 25 | Border | 完成 | `Border` | 背景 / 描边 / 厚度 / 圆角 / 内边距独立，`ContentRect()` 供宿主排内层 |
| 26 | Image | 完成 | `Image` | WIC 解码、Stretch 四模式、圆角蒙版、加载失败占位 |

> **组 B 遗留（不影响"完成"）**
> - TextBlock 只有**单行**省略（`maxLines` 多行截断没做）。
> - Iconography 复制的是完整图标名而不是码位。
> - Border 没有父子布局，所以"圆角裁剪子内容"目前只对 `Image` 生效。
> - Image 的 **NineGrid**（九宫格拉伸）没做，`Stretch` 四模式够用。

## 组 C · 提示与浮层（27）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 27 | ToolTip | 完成 | `ToolTip` | 700ms 悬停、居中锚点、浅色卡片、移出即收、不吞点击 |

## 组 D · 颜色与日期（28–33）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 28 | ColorPicker | 部分 | `ColorPicker` | 色谱 + 亮度条 + 透明度、十六进制输入、最近颜色 |
| 29 | CalendarView | 部分 | `CalendarFlyout` | 月/年视图切换、跨月灰显、单选/多选/范围 |
| 30 | CalendarDatePicker | 待做 | — | 文本框 + 日历浮层，手输日期要校验 |
| 31 | DatePicker | 部分 | `DatePicker` | 三段滚轮列、循环滚动、键盘 |
| 32 | TimePicker | 部分 | `TimePicker` | 时/分（秒可选）、12/24 小时 |
| 33 | Expander | 完成 | Header 箭头旋转、内容高度过渡（`Panel` 子类，靠 `InvalidateChildLayout` 让位） |

## 组 E · 结构与导航（34–43）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 34 | BreadcrumbBar | 完成 | 超宽折叠成 `…`、末项不可点；折叠时先保首项再填尾巴，绝不越界 |
| 35 | SelectorBar | 完成 | 整块胶囊平移 + 变宽（指数追），支持等宽模式 |
| 36 | PagerControl | 完成 | 页码省略号、首末页固定；7 页以内全列，断开只剩一页时直接列出 |
| 37 | PipsPager | 完成 | 圆点 + 箭头，当前页 1.5 倍宽胶囊；超一屏按当前页居中开窗 |
| 38 | TitleBar | 完成 | 图标 + 标题 + 三键，图标全用 `Line` 画；`ButtonRect` / `IsDragArea` 把拖拽区和按钮区切给宿主 |
| 39 | AppWindowTitleBar | 完成 | 静态辅助：去掉系统标题栏 + `WM_NCCALCSIZE` 补边；命中测试由宿主拿 `IsDragArea` 判 |
| 40 | TabView | 完成 | 标签栏 + 内容区；选中项按 WinUI 做成三级实底 + 只圆上两角 + 底边线断开，未选中靠 1px 分隔线分；可关（叉位只在选中/悬停占宽）、可新建、拖着重排；溢出横向滚并自动滚到选中项 |
| 41 | MenuBar | 完成 | 一排菜单名字，点开是 `Menu`；开着时横移换项直接换菜单 |
| 42 | MenuFlyout | 部分 | `Menu` | 子菜单、图标列、快捷键文本、勾选态、滚动（已做） |
| 43 | CommandBarFlyout | 完成 | 紧凑图标按钮（`AppBarButton` compact），放不下时尾巴收进 `…`，点开是 `Menu` |

## 组 F · 布局面板（44–52）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 44 | Grid | 完成 | `Grid` | Pixel/Auto/Star 三档轨道、gap、跨行跨列、`SetCellStretch`；`SetColumnSize` / `SetRowSize` 给轨道 min/max，星轨被夹住后余量回头再分 |
| 45 | StackPanel | 完成 | `StackPanel` | 垂直/水平、gap、内边距、卡片底；`Panel` 基类管父子与事件 |
| 46 | WrapPanel | 完成 | `WrapPanel` | 自动换行、行高取行内最高、横/纵两向 |
| 47 | Canvas | 完成 | `Canvas` | `SetPosition` 绝对定位，尺寸取右下角 |
| 48 | RelativePanel | 待做 | — | 相对约束（左/右/上/下/居中于） |
| 49 | VariableSizedWrapGrid | 待做 | — | 跨格（RowSpan/ColumnSpan） |
| 50 | Viewbox | 完成 | `Viewbox` | 原始 DIP 量、原始 DIP 排，绘制时整体缩放；Stretch 四档（None / Fill / Uniform / UniformToFill） |
| 51 | LayoutPanel | 待做 | — | 自定义测量/排布委托 |
| 52 | Spacing | 完成 | `Spacing.h` | `gap::XXSmall 2 / XSmall 4 / Small 8 / Medium 12 / Large 16 / XLarge 24 / XXLarge 32` |

> `Panel` 已落地（`include/xgui/Panel.h`），六个容器共用它：子控件拥有权、主题整棵树灌、
> 递归 Measure/Arrange/Paint、指针往最内层钻。详见 `Layout.md`。
>
> 另外两个不在 86 项清单里的容器也补上了：`MasonryPanel`（瀑布流，最矮列优先）和
> `FlexPanel`（grow / justify / align / wrap，无 shrink）。`ScrollView` 同时支持
> `ScrollAxis::X / Y / Both` 三档轴。

## 组 G · 图形与绘制（53–57）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 53 | Shape | 待做 | 矩形/椭圆/路径基类，Fill/Stroke/StrokeThickness |
| 54 | Line | 待做 | 端点样式、抗锯齿对齐 |
| 55 | Geometry | 待做 | Path 数据解析（M/L/C/Q/A/Z 子集） |
| 56 | Color | 部分 | 已有 `Color` 类型与派生（HLS 混合），补齐命名色板与对比度计算 |
| 57 | Typography | 部分 | 已有 Type Ramp，补字重与行高矩阵 |

## 组 H · 材质与动效（58–67）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 58 | Acrylic | 待做 | 见 `Materials.md` |
| 59 | SystemBackdrops | 待做 | Mica / Mica Alt 烘焙，见 `Materials.md` |
| 60 | SystemBackdropElement | 待做 | 控件区域内嵌背景材质（`Op::Backdrop`） |
| 61 | RadialGradientBrush | 待做 | 径向渐变（需要 `DrawList` 支持渐变资源） |
| 62 | ThemeShadow | 待做 | 按层级自动投影（Elevation 已有一半） |
| 63 | Composition | 待做 | 组合动画基础（缩放/位移/旋转/透明度） |
| 64 | ImplicitTransition | 待做 | 属性变化自动补间（位移/尺寸/颜色） |
| 65 | PageTransition | 待做 | 页面切换（滑动/淡入/交叉淡入） |
| 66 | EasingFunction | 部分 | `CubicBezier` 已有，补 Spring / Back / Bounce |
| 67 | ParallaxView | 待做 | 滚动视差 |

## 组 I · 集合与视图（68–79）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 68 | ListView | 部分 | 虚拟化清单已落地（`VirtualList`：槽位复用，12,000 项约 8 个实例、选中、行 hover 跟随指针）；待补键盘导航、多选、拖拽排序 |
| 69 | GridView | 待做 | 网格排布、项模板 |
| 70 | ItemsRepeater | 部分 | `VirtualStack`：item 是任意控件树，按可见区间创建/回收、变高缓存、按 kind 分池。缺布局插件化与锚点补偿 |
| 71 | ItemsView | 待做 | 统一集合视图（列表/网格切换） |
| 72 | FlipView | 待做 | 翻页、左右滑、循环 |
| 73 | SemanticZoom | 待做 | 缩放切换两级视图 |
| 74 | PullToRefresh | 待做 | 下拉阻尼 + 阈值触发 |
| 75 | TreeView | 待做 | 展开折叠、缩进、多选、连接线 |
| 76 | RichTextBlock | 待做 | 富文本（粗体/斜体/链接/内联图标） |
| 77 | SwipeControl | 待做 | 左右滑动露出操作项 |
| 78 | CommandBar | 待做 | 主命令 + 溢出菜单 + 紧凑模式 |
| 79 | SplitView | 待做 | 侧栏（Overlay / Inline / Compact） |

> **容器先行**：`ScrollView`（视口裁切 + 平移 + overlay 滚动条 + 平滑跟随）与
> `VirtualList`（数据驱动、槽位复用）已落地，不依赖 `Layout` 抽象，设计见
> `Containers.md`。GridView / ItemsRepeater / FlipView 等复用同一套槽位池。

## 组 J · 数据与浮层（80–86）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 80 | TableView | 待做 | 表头固定、列宽拖拽、行选中 |
| 81 | Chart | 待做 | 折线/柱状/饼三件套，坐标轴与图例 |
| 82 | Popup | 完成 | `Popup` 基类 |
| 83 | Flyout | 部分 | `Popover` + `Menu` 已具备，补"任意内容 Flyout"与定位策略 |
| 84 | ContentDialog | 部分 | `Dialog` 已有模态，补按钮布局（主/次/关闭）与遮罩动画 |
| 85 | TeachingTip | 待做 | 指向性气泡、箭头、主次按钮、逐页引导 |
| 86 | NavigationView | 部分 | `Nav` 已有侧栏，补折叠/迷你模式/设置项 |

## 统计

- 完成：1–15、17–27、33–41、43、44–47、50、52、82（含 16 已移除）
- 部分：28、29、31、32、42、56、57、66、68、70、83、84、86
- 待做：30、48、49、51、53–55、58–65、67、69、71–81、85
