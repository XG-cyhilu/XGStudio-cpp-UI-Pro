# XGStudio-cpp-UI-Pro · 控件覆盖计划

> 目标：把 WinUI Gallery 那一整套控件在自绘 Direct2D 1.1 上做到"看得过去 → 用起来对 → 观感经得起放大"。
> 本文是唯一权威清单，每完成一项就在这里改状态。

---

## 1. 现状底座

已经能用的东西（新控件不要重复造）：

| 能力 | 位置 | 说明 |
| --- | --- | --- |
| 绘制命令层 | `DrawList` | FillRect / FillRound / StrokeRound / Shadow / Text / Line / Circle / PushClip(Round) / PushLayer / **PushTransform** |
| 渲染器 | `Renderer` | D2D 1.1 + DComp，脏区重绘、阴影位图预烘、圆角几何缓存、变换栈 |
| 主题 / 令牌 | `Theme` / `packs/fluent2` | Fluent 2 token，可换主题、可派生强调色 |
| 动效 | `Motion` / `Easing` | `CubicBezier` 真解，Fluent 曲线族已就位 |
| 浮层 | `Popup` / `PopupHost` | 锚点定位、翻转、覆盖式、缩放淡入、点击外关闭、Esc、滚轮转发 |
| 文本 | `Renderer::AddText` / `TextBounds` | 图标与文字统一走 DWrite，advance 已修正 |
| 图标 | `IconSet` | `icons.ttf` + `icons.json`（10296 键） |

---

## 2. 清单总览

状态：✅ 已完成 · 🟡 部分完成 · ⬜ 待做

### 组 A · 按钮与选择（1–18）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 1 | Button | ✅ | `Button` | 4 种外观（primary / secondary / subtle / transparent）、icon+text、禁用、焦点框 2px 外扩 |
| 2 | RepeatButton | ✅ | `RepeatButton` | 按住重复触发，间隔可配 |
| 3 | ToggleButton | ✅ | `ToggleButton` | checked 底色切换、取消高亮不弹 |
| 4 | DropDownButton | ✅ | `DropDownButton` | 点击出 Flyout、chevron 180° 贝塞尔翻转 |
| 5 | SplitButton | ✅ | `SplitButton` | 左右分区、hover 时分割线消失、两块各自状态 |
| 6 | ToggleSplitButton | ✅ | `ToggleSplitButton` | checked 主区变色，副区仍下拉 |
| 7 | CheckBox | ✅ | `Checkbox` | 三态（勾 / 横 / 空）、勾选描边动画 |
| 8 | RadioButton | ✅ | `Radio` | 组内互斥（同组只留一个）、圆点缩放 |
| 9 | HyperlinkButton | 🟡 | `Link` | 下划线 hover 展开、访问态、内嵌图标 |
| 10 | AppBarButton | ⬜ | — | 图标上标签下、紧凑尺寸、溢出折叠 |
| 11 | AppBarToggleButton | ⬜ | — | AppBarButton + checked |
| 12 | AppBarSeparator | ⬜ | — | 1px 竖线 + 两侧留白 |
| 13 | Slider | ✅ | `Slider` | 拖动实时跟随、弹簧阻尼、吸附步进、↑↓←→ 可调 |
| 14 | ProgressRing | 🟡 | `Spinner` | 不确定态旋转（非匀速）、确定态弧长过渡、尺寸档 |
| 15 | ProgressBar | ⬜ | — | 确定 / 不确定 / 暂停 / 错误 四态，Fluent 2 配色 |
| 16 | RatingControl | ⬜ | — | 星级 hover 预览、点击置灰、清除、键盘调节 ⚠️ 曾按要求删过，本计划按新清单恢复 |
| 17 | ToggleSwitch | ✅ | `Switch` | 滑块位移贝塞尔、on/off 文本位、按住拖动 |
| 18 | PersonPicture | 🟡 | `Avatar` | 图片 / 缩写 / 图标三种源、在线小圆点、尺寸档 |

### 组 B · 文本与输入（19–26）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 19 | TextBlock | 🟡 | `Text` | Type Ramp 全套（12/14/16/20/28/40）、字重、单行省略 |
| 20 | TextBox | ✅ | `Input` | placeholder、清除按钮、字数计数、多行、IME 组字不抖 |
| 21 | PasswordBox | ✅ | `PasswordBox` | 显示/隐藏按钮、掩码字符 |
| 22 | NumberBox | ✅ | `NumberBox` | 上下 spin、↑↓ 步进、无效值回弹、格式串 |
| 23 | IconElement | 🟡 | `Icon` | 16/20/24 三档、实心/描边切换、与文字基线对齐 |
| 24 | Iconography | 🟡 | 画廊第 1 页 | 图标总览网格、名称可查、点击复制码位 |
| 25 | Border | ⬜ | — | 圆角 / 描边 / 背景三层独立，圆角裁剪子内容 |
| 26 | Image | ⬜ | — | Stretch 四模式、NineGrid、加载失败占位 |

### 组 C · 提示与浮层（27）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 27 | ToolTip | ✅ | `ToolTip` | 700ms 悬停、居中锚点、浅色卡片、移出即收、不吞点击 |

### 组 D · 颜色与日期（28–33）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 28 | ColorPicker | 🟡 | `ColorPicker` | 色谱 + 亮度条 + 透明度、十六进制输入、最近颜色 |
| 29 | CalendarView | 🟡 | `CalendarFlyout` | 月/年视图切换、跨月灰显、单选/多选/范围 |
| 30 | CalendarDatePicker | ⬜ | — | 文本框 + 日历浮层，手输日期要校验 |
| 31 | DatePicker | 🟡 | `DatePicker` | 三段滚轮列、循环滚动、键盘 |
| 32 | TimePicker | 🟡 | `TimePicker` | 时/分（秒可选）、12/24 小时 |
| 33 | Expander | ⬜ | — | Header 箭头旋转、内容高度过渡、可多开/累加 |

### 组 E · 结构与导航（34–43）

| # | 控件 | 状态 | 现有载体 | 验收要点 |
| --- | --- | --- | --- | --- |
| 34 | BreadcrumbBar | ⬜ | — | 超宽折叠成 `…`、末项不可点、点击逐级回退 |
| 35 | SelectorBar | ⬜ | — | 胶囊指示器滑动（弹簧）、等宽/自适应、超宽滚动 |
| 36 | PagerControl | ⬜ | — | 页码省略号、首末页固定、跳转输入 |
| 37 | PipsPager | ⬜ | — | 圆点、超多页折叠、循环 |
| 38 | TitleBar | ⬜ | — | 图标 + 标题 + 三键，拖拽区与按钮区分离 |
| 39 | AppWindowTitleBar | ⬜ | — | 与 DWM 命中测试联动、最大化时按钮位移 |
| 40 | TabView | ⬜ | — | 标签拖拽重排、关闭、新建按钮、溢出滚动 |
| 41 | MenuBar | ⬜ | — | 横向菜单、hover 换菜单、Alt 激活 |
| 42 | MenuFlyout | 🟡 | `Menu` | 子菜单、图标列、快捷键文本、勾选态、滚动（已做） |
| 43 | CommandBarFlyout | ⬜ | — | 主区 + 溢出区两点展开（…） |

### 组 F · 布局面板（44–52）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 44 | Grid | ⬜ | 行列定义、Star/Auto/Pixel、跨行列 |
| 45 | StackPanel | ⬜ | 水平/垂直，间距 |
| 46 | WrapPanel | ⬜ | 自动换行，行高取最大 |
| 47 | Canvas | ⬜ | 绝对定位，不参与测量 |
| 48 | RelativePanel | ⬜ | 相对约束（左/右/上/下/居中于） |
| 49 | VariableSizedWrapGrid | ⬜ | 跨格（RowSpan/ColumnSpan） |
| 50 | Viewbox | ⬜ | 等比缩放到容器 |
| 51 | LayoutPanel | ⬜ | 自定义测量/排布委托 |
| 52 | Spacing | ⬜ | 统一间距令牌（4/8/12/16…） |

> **前置条件**：需要在 `Control` 之外补一层 `Layout` 抽象（Measure/Arrange + 期望尺寸 + 子项集合），
> 否则这组只能各自写死坐标。这是 M7 的第一件事。

### 组 G · 图形与绘制（53–57）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 53 | Shape | ⬜ | 矩形/椭圆/路径基类，Fill/Stroke/StrokeThickness |
| 54 | Line | ⬜ | 端点样式、抗锯齿对齐 |
| 55 | Geometry | ⬜ | Path 数据解析（M/L/C/Q/A/Z 子集） |
| 56 | Color | 🟡 | 已有 `Color` 类型与派生（HLS 混合），补齐命名色板与对比度计算 |
| 57 | Typography | 🟡 | 已有 Type Ramp，补字重与行高矩阵 |

### 组 H · 材质与动效（58–65）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 58 | Acrylic | ⬜ | 亚克力：背景模糊 + 噪点 + 着色，需 DWM/DComp 配合 |
| 59 | SystemBackdrops | ⬜ | Mica / Acrylic / Tabbed 三种系统背景 |
| 60 | SystemBackdropElement | ⬜ | 控件区域内嵌背景材质 |
| 61 | RadialGradientBrush | ⬜ | 径向渐变（需要 `DrawList` 支持渐变资源） |
| 62 | ThemeShadow | ⬜ | 按层级自动投影（Elevation 已有一半） |
| 63 | Composition | ⬜ | 组合动画基础（缩放/位移/旋转/透明度） |
| 64 | ImplicitTransition | ⬜ | 属性变化自动补间（位移/尺寸/颜色） |
| 65 | PageTransition | ⬜ | 页面切换（滑动/淡入/交叉淡入） |
| 66 | EasingFunction | 🟡 | `CubicBezier` 已有，补 Spring / Back / Bounce |
| 67 | ParallaxView | ⬜ | 滚动视差 |

### 组 I · 集合与视图（68–79）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 68 | ListView | ⬜ | 虚拟化列表、选中、多选、拖拽排序 |
| 69 | GridView | ⬜ | 网格排布、项模板 |
| 70 | ItemsRepeater | ⬜ | 布局可插拔的重复器（上面 Layout 抽象的宿主） |
| 71 | ItemsView | ⬜ | 统一集合视图（列表/网格切换） |
| 72 | FlipView | ⬜ | 翻页、左右滑、循环 |
| 73 | SemanticZoom | ⬜ | 缩放切换两级视图 |
| 74 | PullToRefresh | ⬜ | 下拉阻尼 + 阈值触发 |
| 75 | TreeView | ⬜ | 展开折叠、缩进、多选、连接线 |
| 76 | RichTextBlock | ⬜ | 富文本（粗体/斜体/链接/内联图标） |
| 77 | SwipeControl | ⬜ | 左右滑动露出操作项 |
| 78 | CommandBar | ⬜ | 主命令 + 溢出菜单 + 紧凑模式 |
| 79 | SplitView | ⬜ | 侧栏（Overlay / Inline / Compact） |

### 组 J · 数据与浮层（80–86）

| # | 控件 | 状态 | 说明 |
| --- | --- | --- | --- |
| 80 | TableView | ⬜ | 表头固定、列宽拖拽、行选中 |
| 81 | Chart | ⬜ | 折线/柱状/饼三件套，坐标轴与图例 |
| 82 | Popup | ✅ | `Popup` 基类 |
| 83 | Flyout | 🟡 | `Popover` + `Menu` 已具备，补"任意内容 Flyout"与定位策略 |
| 84 | ContentDialog | 🟡 | `Dialog` 已有模态，补按钮布局（主/次/关闭）与遮罩动画 |
| 85 | TeachingTip | ⬜ | 指向性气泡、箭头、主次按钮、逐页引导 |
| 86 | NavigationView | 🟡 | `Nav` 已有侧栏，补折叠/迷你模式/设置项 |

---

## 3. 页面与里程碑

画廊按"一组一页"扩，避免一页塞爆还要滚动。

| 里程碑 | 页面 | 覆盖编号 | 状态 |
| --- | --- | --- | --- |
| M1 | P1 基础 | 19, 23, 24, 56, 57 | ✅ |
| M2 | P2 输入 | 7, 8, 13, 17, 20 | ✅ |
| M3 | P3 按钮家族 | 1–6 | ✅ |
| M4 | P4 字段家族 | 21, 22, 31, 32, 28 | ✅ |
| M5 | P5 选择与浮层 | 27, 42, 82, 83, 84 | 🟡 收尾 |
| M6 | P6 结构与导航 | 33–43, 86 | ⬜ 空壳 |
| M7 | P7 布局与面板 | 44–52, 25, 26 | ⬜ |
| M8 | P8 图形与绘制 | 53–55, 61 | ⬜ |
| M9 | P9 集合与数据 | 68–81 | ⬜ |
| M10 | P10 图表与富内容 | 76, 80, 81 | ⬜ |
| M11 | P11 材质与动效 | 58–60, 62–67 | ⬜ |
| M12 | P12 应用栏与通知 | 9–12, 16, 15, 78, 85 | ⬜ |

**推进顺序**：M6 → M7（先补 Layout 抽象）→ M9（依赖 M7）→ M8 → M12 → M10 → M11。
材质放最后，因为 Acrylic/Mica 要动 DWM 与合成器，风险最高。

---

## 4. 每个控件的完成标准

一个控件算"完成"，四条全过：

1. **状态齐全**：normal / hover / pressed / focused / disabled / checked（如适用），且都截图核对过。
2. **交互对齐 Fluent**：hover 抬升用 `decelerateMid`、按下回弹用 `accelerateMin`、展开 167ms、点击不穿透。
3. **键盘与 IME**：Tab 可聚焦、方向键可操作、Esc 可退出；输入框组字不抖动。
4. **像素**：1px 描边落在设备像素中心；图标居中误差 ≤ 1px；非整数缩放下不糊边。

---

## 5. 横向工程要求

- **布局抽象**：M7 前必须落地 `Layout`（Measure/Arrange/DesiredSize），否则面板与虚拟化无从谈起。
- **虚拟化**：ListView/GridView/ItemsRepeater 共用一套回收池，10 万项不卡。
- **渐变与材质**：`DrawList` 需要新增 `FillGradient`（线性/径向）与图层混合，Acrylic 才有地方落。
- **动效统一**：所有动画走 `Motion`，禁止各控件自己攒计时器；曲线只从 `curves::` 取。
- **主题**：新控件一律先写 token（`packs/fluent2/Pack.cpp`），不许在绘制里写死颜色。
- **性能红线**：稳态重绘单帧 draw call < 800；hover 动画期间 CPU 单核 < 8%。

---

## 6. 已知坑（别再踩）

- 图标 `IDWriteTextLayout` 的 maxWidth 必须给 `字号`，给 `2×字号` 会让字形整体右偏 8px。
- `HitTestTextPosition` 取推进宽时 `trailing` 必须传 TRUE，否则单字符返 0 宽、图标直接不画。
- `PopupHost::PointerDown` 对纯显示浮层（ToolTip）必须放行，否则提示控件要点两下。
- 浮层关闭要清悬停计时，否则 700ms 后立刻又弹回来。
- 阴影单层 alpha 低于 4/255 会被 8bit 量化抹平，堆层数没用。
- `Set-Content -Value <数组>` 会拼成一行，多行改文件用编辑工具。

---

## 7. 变更记录

| 日期 | 变更 |
| --- | --- |
| 2026-12-05 | 重写：按 WinUI Gallery 全量 86 项重排，状态对齐到当前代码，补 M6–M12 与 Layout 前置条件 |
