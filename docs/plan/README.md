# XGStudio-cpp-UI-Pro · 计划总览

> 目标：把 WinUI Gallery 那一整套控件在自绘 Direct2D 1.1 上做到"看得过去 -> 用起来对
> -> 观感经得起放大"。

## 文件索引

| 文件 | 内容 |
| --- | --- |
| `README.md` | 本文：现状底座、完成标准、横向要求、已知坑 |
| `Controls.md` | 86 项控件清单与逐项状态，按 A–J 分组 |
| `Milestones.md` | 画廊页面划分、里程碑、推进顺序 |
| `Materials.md` | Mica / Acrylic 的配方、参数、接口与落地顺序 |
| `Changelog.md` | 变更记录 |
| `Layout.md` | Panel 父子布局地基与六个面板、滚动容器的轴 |

另：`docs/PLAN.md` 是更早写的**设计文档**（定位、三条底线、接口约定），和这里的执行清单
是两份东西，别混。

## 1. 现状底座

已经能用的东西（新控件不要重复造）：

| 能力 | 位置 | 说明 |
| --- | --- | --- |
| 绘制命令层 | `DrawList` | FillRect / FillRound / StrokeRound / Shadow / Text / Line / Circle / PushClip(Round) / PushLayer / PushTransform / PushTranslate / PushRotate / Underline / Bitmap |
| 渲染器 | `Renderer` | D2D 1.1 + DComp，脏区重绘、阴影位图预烘、圆角几何缓存、变换栈 |
| 主题 / 令牌 | `Theme` / `packs/fluent2` | Fluent 2 token，可换主题、可派生强调色 |
| 动效 | `Motion` / `Easing` | `CubicBezier` 真解，Fluent 曲线族已就位；浮层可单独设时长与曲线 |
| 浮层 | `Popup` / `PopupHost` | 锚点定位、翻转、覆盖式、滑入/绕中线展开、点击外关闭、Esc、滚轮转发、退场动画 |
| 文本 | `Renderer::AddText` / `TextBounds` | 图标与文字统一走 DWrite，advance 已修正 |
| 图标 | `IconSet` | `icons.ttf` + `icons.json`（10296 键） |
| 位图 | `Bitmap.cpp` / `Op::Bitmap` | WIC 解码 + 路径缓存，圆角蒙版 |
| 父子布局 | `Panel` / `Grid` / `WrapPanel` / `Canvas` / `MasonryPanel` / `FlexPanel` | 子控件拥有权 + 递归 Measure/Arrange/Paint + 轨道、换行、瀑布流、弹性盒 |

## 2. 每个控件的完成标准

一个控件算"完成"，四条全过：

1. **状态齐全**：normal / hover / pressed / focused / disabled / checked（如适用），
   且都截图核对过。
2. **交互对齐 Fluent**：hover 抬升用 `decelerateMid`、按下回弹用 `accelerateMin`、
   展开 167ms、点击不穿透。
3. **键盘与 IME**：Tab 可聚焦、方向键可操作、Esc 可退出；输入框组字不抖动。
4. **像素**：1px 描边落在设备像素中心；图标居中误差 ≤ 1px；非整数缩放下不糊边。

## 3. 横向工程要求

- **布局**（已完成）：`Panel` 提供 Measure/Arrange 递归、子控件拥有权、主题整树灌、
  指针深钻；`StackPanel` / `Grid` / `WrapPanel` / `Canvas` / `MasonryPanel` / `FlexPanel`
  基于它，`ScrollView` 支持 X / Y / Both 三档轴，见 `Layout.md`。
  仍缺 RelativePanel / Viewbox / 通用的子控件对齐属性。
- **虚拟化**：ListView / GridView / ItemsRepeater 共用一套回收池，10 万项不卡。
- **渐变与材质**：`DrawList` 需要新增 `FillGradient`（线性/径向）与图层混合，
  Acrylic 才有地方落。
- **动效统一**：所有动画走 `Motion`，禁止各控件自己攒计时器；曲线只从 `curves::` 取。
- **主题**：新控件一律先写 token（`packs/fluent2/Pack.cpp`），不许在绘制里写死颜色。
- **性能红线**：稳态重绘单帧 draw call < 800；hover 动画期间 CPU 单核 < 8%。

## 4. 已知坑（别再踩）

- 图标 `IDWriteTextLayout` 的 maxWidth 必须给 `字号`，给 `2×字号` 会让字形整体右偏 8px。
- `HitTestTextPosition` 取推进宽时 `trailing` 必须传 TRUE，否则单字符返 0 宽、图标直接不画。
- `PopupHost::PointerDown` 对纯显示浮层（ToolTip）必须放行，否则提示控件要点两下。
- 浮层关闭要清悬停计时，否则 700ms 后立刻又弹回来。
- 阴影单层 alpha 低于 4/255 会被 8bit 量化抹平，堆层数没用。
- 截图自检时 `Control::Tick` 和 `TickAnimation` 都要推，只推前者状态色永远停在起点。
- `Set-Content -Value <数组>` 会拼成一行，多行改文件用编辑工具。
