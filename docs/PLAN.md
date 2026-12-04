# XGStudio-cpp-UI-Pro 设计文档（PLAN）

> 这份文档就是项目的"记忆"。上下文丢了就靠它恢复：所有已拍板的决策、接口约定、当前进度和已知坑都在这里。

## 1. 定位

XGStudio-cpp-UI 的升级版。Direct2D 1.1（`ID2D1DeviceContext` + D3D11 + DXGI）自绘控件库，两套设计语言（Microsoft Fluent 2 / Google MD3）共用一个核心。

不改的三条底线：

1. **核心零默认**：库本体不内置任何设计值，只提供机制。Fluent2 / MD3 是平级的可选预设包，删掉它们核心仍可编译运行。
2. **全部由使用者调节**：颜色、圆角、高度、阴影、动效、字体……都能改，且能在运行时改。
3. **性能与美观优先**：脏区 + 持久 layer 是硬指标，不允许为了简单退化成全量重绘。

## 2. 组件清单（47 个）

Accordion · Avatar · Avatar group · Badge · Breadcrumb · Button · Card · Carousel · Checkbox · Combobox · Dialog · Divider · Drawer · Dropdown · Field · Fluent provider · Icon · Image · Info label · Input · Label · Link · List · Menu · Message bar · Nav · Persona · Popover · Progress bar · Radio group · Rating · Searchbox · Select · Skeleton · Slider · Spin button · Spinner · Switch · Tablist · Tag · Tag picker · Text · Textarea · Toast · Toolbar · Tooltip · Tree

依赖顺序排期（不按字母序）：

1. 地基：Fluent provider、Text、Icon、Divider、Skeleton、Spinner、Badge、Tag、Avatar、Avatar group、Image
2. 输入：Label、Field、Info label、Input、Textarea、Searchbox、Checkbox、Radio group、Switch、Slider、Spin button、Rating、Button、Link
3. 选择器/弹层：Select、Combobox、Dropdown、Menu、Popover、Tooltip、Tag picker、Toast、Message bar
4. 结构与导航：Card、Accordion、Tablist、List、Tree、Breadcrumb、Nav、Toolbar、Progress bar
5. 重型：Dialog、Drawer、Carousel

## 3. "高度"（elevation）的定义

**不是枚举，是浮点数 + 使用者定义的阴影规格。**

```cpp
struct ShadowLayer { float sigma; float dx, dy; Color color; };
struct ShadowSpec  { ShadowLayer layers[3]; int count; };
```

- 悬停加高、按下减高、阴影偏移、层数，全部由使用者决定，库不预设 `hover +1 / press -1`。
- 库只负责"我现在 hover 了"，把状态暴露出去；"状态→高度"是使用者写的策略。
- 策略支持**按组件名合并覆盖**：`Set("Button", policy)`、`Set("Button/primary", policy)`，精确名 > 组件名 > 全局默认。
- 投影同时承载：阴影 + 表面着色（MD3 tint）+ 描边，两者都能关掉。

## 4. 配置级联（预设 < xml < cpp）

```
Origin::Preset = 0  <  Origin::Xml = 1  <  Origin::Code = 2
```

- 同一 token 多次写入按 Origin 优先级取值，同源内后写覆盖先写。
- Code 层写过某 token，Xml 对该 token 的修改被永久压制，且**必须告警**（"已由代码声明，xml 值被忽略"）。
- 类型校验失败丢弃该值、保留上一个有效值，不能让一行 xml 崩掉整片 UI。
- 解析结果**快照化**：控件在样式失效时生成不可变 resolved style，绘制只读快照，不在帧里查表/比字符串。
- xml 支持热重载：重建快照 → 整树标脏。
- token 带包名空间：`fluent2.radius.control`、`md3.shape.corner`、`core.motion.*`。不做"通用语义名硬映射"，那会变成第三种语言。

## 5. 两套设计语言

- 目录上 `core/` 与 `packs/fluent2`、`packs/md3` 平级，可同时链接、运行时可切换、同进程开两个窗口各用一套。
- 核心头文件不允许 include 任何 pack，不允许出现任何一方的常量。
- "md3 / fluent2 完全分家、只共用渲染器"是兜底方案，默认不用。
- 差异维度进 token：颜色角色、状态层（MD3 8/10/10/16%）、动效曲线与时长、字体、图标字体（FluentSystemIcons / Material Symbols）、组件变体（MD3 五态按钮）。

## 6. 渲染器（Gfx）

### 6.1 设备与呈现

- D3D11 硬件设备（WARP 兜底），`ID2D1Device` + `ID2D1DeviceContext`，一个 D2D device 服务多个窗口。
- 合成交换链（`CreateSwapChainForComposition`、`PREMULTIPLIED`、FLIP_SEQUENTIAL、双缓冲）+ DirectComposition；普通 `CreateSwapChainForHwnd` 作为兜底路径。
- 呈现不走 D2D：场景纹理 → `CopySubresourceRegion` 脏区拷进后备缓冲。原因：合成交换链后备缓冲用 `CreateBitmapFromDxgiSurface` 会返回 `E_INVALIDARG`。

### 6.2 帧模型（性能命门）

1. 一块**跨帧保留的场景位图**（`D2D1_BITMAP_OPTIONS_TARGET`，背后是自有 D3D 纹理，便于截图回读）。
2. 每帧只重绘脏区（含阴影外扩、动画区域）。
3. 每个后备缓冲各自累积"自上次写入以来"的脏区；呈现时只拷自己那一份，然后清空。
4. **阴影必须在 `BeginDraw` 之前预烘焙**：烘焙要切渲染目标，在 BeginDraw 里切会 `D2DERR_WRONG_STATE`，整帧后续命令全丢。

### 6.3 命令层（封装）

控件和设计语言只写 POD 命令，拿不到设备上下文：

```cpp
struct Cmd { Op op; uint32_t a, b; float f[8]; Color color; };
```

- 命令存句柄（文本/阴影/几何），不存 `std::wstring`、不存 COM 指针。
- 每帧复用同一块命令内存，稳态零堆分配。
- 文本、画笔、圆角裁剪几何、effect 实例全部缓存，绝不在帧循环里 `CreateEffect`。
- 阴影按 `(规格, 圆角, 尺寸)` 烘焙缓存，LRU 上限 96；动画只缩放绘制，不重烘。

### 6.4 性能契约（CI 门槛）

- 稳态（无动画无输入）：单帧 CPU ≤ 1ms，堆分配 0。
- 悬停动画：帧预算 8.3ms（120Hz 余量）。
- 阴影缓存命中率 ≥ 95%；冷启动烘焙 ≤ 50ms。
- 固定压测场景：500 卡网格、万节点 Tree、长列表滚动 + 弹层。
- 空闲 GPU 占用 0（没动画就不 present）。

## 7. 布局 / 输入 / 无障碍

- 自研约束式布局（Stack + 约束 + DirectWrite 测量），47 个组件共用。
- 命中测试用几何 `FillContainsPoint` + 命中扩展（2~4px），阴影不参与命中。
- 焦点顺序显式注册，不靠坐标推算。
- 无障碍：**元数据进核心**（role/name/value/state/父子/矩形），UIA 服务端后置；Toast/Message bar 预留 live region，Dialog/Drawer 预留 modality。

## 8. 目录结构（目标）

```
include/xgui/        公开头：Types, DrawList, Renderer, Theme, Layout, Control…
src/                 DrawList/Gfx/Paint/Text/Shadow + 后续 TokenStore/Layout/Controls
packs/fluent2/       预设包（独立编译单元）
packs/md3/
demo/                演示程序
tools/               自检（离屏渲染、token 对比度、布局检查）
docs/                设计文档与截图
```

## 9. 里程碑

- **M1 渲染器内核**（完成）：设备/交换链/DComp、场景位图、每缓冲脏区、D3D 部分拷贝、命令层、文本/阴影缓存、画笔与裁剪栈、离屏 PNG 自检。
- **M2 Token 与控件基类**（完成）：Theme 三级级联 + xml 解析与热重载、StyleSnapshot、Fluent2 预设包、Control 基类（状态位/高度过渡/布局/无障碍元数据）。35 项自检全过。
- **M3 地基组件**：Text/Icon/Divider/Badge/Tag/Avatar/Skeleton/Spinner。
- **M4 输入组件**：Button/Link/Input/Checkbox/Radio/Switch/Slider/Rating/Spin/Search/Field。
- **M5 弹层与选择器**：Popover/Tooltip/Menu/Dropdown/Select/Combobox/Toast/Message bar/Tag picker。
- **M6 结构导航**：Card/Accordion/Tablist/List/Tree/Breadcrumb/Nav/Toolbar/Progress。
- **M7 重型**：Dialog/Drawer/Carousel。
- **M8 收尾**：UIA、性能压测、两套预设打磨、示例应用。

## 10. 决策记录（含踩过的坑）

| 问题 | 结论 |
| --- | --- |
| 脏区 + layer 保留？ | 必须保留，性能测试硬指标 |
| DirectComposition？ | 从第一天就用，per-pixel alpha / 无 resize 闪白 / DWM 合成 |
| 阴影默认策略 | 预烘焙 + 动画缩放近似，量化档位作为可选精度模式 |
| 渲染器对外 | 封装成 DrawList，语言包只写命令 |
| 无障碍 | 元数据进核心，UIA 后置 |
| 状态→高度覆盖粒度 | 按组件名合并覆盖（`Button`、`Button/primary`） |

已踩：

1. `WNDCLASSEXW` 忘写 `cbSize` → `RegisterClassEx` 失败 → 进程 exit 1，窗口不出现。
2. 合成交换链后备缓冲 `CreateBitmapFromDxgiSurface` → `E_INVALIDARG`（0x80070057）。改走 D3D 拷贝。
3. 阴影懒烘焙在 `BeginDraw` 内切目标 → `D2DERR_WRONG_STATE`（0x88990001），后续命令全丢。改成绘制前预扫描。
4. `Rect::Intersects` 的 `!(a||b||c||d)` 写法在 MSVC 19.44 下结果与手算不一致（实测 method=0 / manual=1）。已换成 `x < o.x+o.w && …` 标准写法。**其它同类取反写法要复查。**
5. 脏区必须包含**阴影外扩**（约 3σ + |offset| + 2），否则抬升/回落会残留幽灵阴影，看起来像旁边的卡片也在浮。
6. `GetCurrentBackBufferIndex` 在 `IDXGISwapChain3`（dxgi1_4.h），不在 2 上。
7. `GetWindowRect` 截图会把 Windows 隐形调整边框（约 8px）算进去，画面边缘那圈"残影"是桌面，不是渲染 bug。
8. **合成交换链的后备缓冲不能做局部更新**（2026-12-04 定位）：`GetCurrentBackBufferIndex` 实测恒定返回 0，且对"正在显示的那块"写入会被丢弃/延迟生效，屏幕就成了"旧帧 + 局部新像素"的拼贴 → 悬停动画时旁边的卡片在抖。
   - 判据：整屏重绘（F11）不抖、局部重绘抖；我们加的"上屏前回读后备缓冲 vs 场景位图逐像素比对"直接抓到不一致（buffer 0 整屏 781564 px 全错）。
   - 结论：**绘制限量，呈现整帧拷贝**。D2D 只画脏区（性能契约不变），Present 前把场景整块 `CopySubresourceRegion` 到所有后备缓冲，一次 1084×721 blit 约 0.2ms（4K 约 1~2ms）。
   - 反面教训：不要为了"省一次 blit"去猜缓冲轮转（`presentCount % backCount` 之类），猜错就是把整个窗口闪起来。

## 11. 开放问题
- 弹层/Drawer 的 z 栈编号规则（与高度分层统一）。
- MD3 ripple 需要侵入组件内部生命周期，是否单独给 pack 开钩子。
- 图标：图标字体 vs 矢量；两套字形光学对齐参数。
- 文本批处理：同 format 的 layout 合并提交，目标把整帧 1.9ms 再砍一半。

## 12. M2 已落地（2026-12-04）

- `include/xgui/Theme.h` — `Theme`：每 token 三个来源槽（Preset/Xml/Code），取值时取最高优先级；xml 若被代码压制会告警一次；`LoadXml` / `LoadXmlFile` / `ReloadXml` 支持热重载；版本号变化驱动控件懒重建。
- `include/xgui/Style.h` — `StyleSnapshot`：借用主题的共享扁平表（同版本只有一个实例），键解析顺序 `<前缀>.<key>` → `core.<key>` → `<key>`；缺值一律给调用方 fallback。
- `include/xgui/Control.h` — `Control`：状态位（Hovered/Pressed/Focused/Disabled/…）、`ElevationMap`（使用者填的状态→高度映射）、线性高度过渡、`Measure/Arrange`、`DamageBounds`、`A11yInfo`、显式 `TabIndex`；`OnStyleChanged` 是把 token 解析进 POD 的唯一时机，帧内不查表。
- `include/xgui/packs/Fluent2.h` + `packs/fluent2/Pack.cpp` — 预设包全部以 `Origin::Preset` 写入，可整包不链接。
- `tools/themecheck.cpp` — 35 项断言：级联优先级、xml 覆盖预设、代码压制 xml 并告警、坏 token 不影响其它 token、热重载、快照命名空间回退、高度过渡时序、空主题可运行。
- `tools/damagecheck.cpp`：逐帧验证"局部重绘 == 整帧重绘"逐像素一致（40 帧动画 0 差异），另量化悬停阴影对邻卡的影响（右邻 149px、最大灰度差 1，肉眼不可见）。\n- demo 诊断开关：F8 逐帧日志、F9 关阴影、F11 整屏重绘、F12 导出场景位图。\n- demo 已接入：`theme.xml` 放 exe 旁即生效，F5 热重载。`docs/screenshots/theme-radius6.png` 与 `theme-radius12.png` 是同一份 xml 把 `card.radius` 从 6 改成 12 后的对照。

## 13. M3 已落地（2026-12-04）：八件地基组件

组件（`include/xgui/components/*.h`，实现 `src/components/*.cpp`，每个组件一个编译单元）：

| 组件 | 关键点 | 主要 token |
| --- | --- | --- |
| Text | 语义色 primary/secondary/disabled；可换行、可对齐；测量靠 `Renderer::AddText` | `text.font.size/weight`、`text.primary/secondary/disabled` |
| Icon | 走 **Fluent 官方图标字体**（私有集合），不依赖系统字体；缺字体才回落 Segoe MDL2 / UI Symbol | `icon.font/size/color` |
| Divider | 水平/垂直、粗细、缩进 | `divider.color/thickness/inset` |
| Badge | 空内容退化成圆点；计数徽标自适应宽度 | `badge.bg/fg/minHeight/paddingH/dotSize/font.*` |
| Tag | rest / hover / selected 三档底色，可带关闭字形 | `tag.bg`、`tag.bg.hover/selected`、`tag.fg(.selected)`、`tag.paddingH/gap/glyph.size` |
| Avatar | 圆/圆角方；缩写位；可单独指定底色 | `avatar.size/radius/bg/fg/font.*` |
| Skeleton | 呼吸用亮度脉动近似（不需要渐变笔刷），`Tick` 返回脏标记 | `skeleton.bg/height/radius/minAlpha/maxAlpha/speed` |
| Spinner | 折线拼弧，零路径几何缓存；`Tick` 推进角度 | `spinner.color/track/size/stroke/speed/sweep` |

基础设施随 M3 一起补的：

- `Control::Measure(const Size&, Renderer*)` —— 文本类组件必须能拿渲染器量字；`Control::Tick(float)` —— 非高度类动画（骨架呼吸、Spinner 旋转）的统一入口。
- `Renderer::HasFontFamily` / `LoadFontFile` / `LoadedFontFamily` —— 用 `IDWriteFactory5` + `IDWriteFontSetBuilder` 把 TTF 挂成私有字体集合（不装系统）；`CreateTextFormat` 的第二个参数传私有集合即可。
- `IconSet`（`include/xgui/IconSet.h`）—— 读 `FluentSystemIcons-Regular.json` 的 name→codepoint 扁平表，`Glyph("add_24_regular")` 直接取码位。
- demo 目标 `XGUIGallery`（`demo/gallery.cpp`）：八件组件同屏验收，Spinner/Skeleton 会动，Tag 可悬停。exe 旁放 `icons.ttf` + `icons.json` 即启用官方图标字体。
- 预设包新增全部 M3 token（都是 `Origin::Preset`，可被 xml / 代码覆盖）。
- 截图：`docs/screenshots/m3-components.png`。

踩坑：

1. **缺字体时 DWrite 画的是豆腐块，宽度不为 0**，靠"量出来宽度是 0 就回落"永远不触发 —— 必须查系统字体表（`FindFamilyName`）。Win10 LTSC 没有 `Segoe Fluent Icons`，只有 `Segoe MDL2 Assets`。
2. `IDWriteFontSetBuilder` 只有 `AddFontFaceReference`；路径版 `AddFontFile(const WCHAR*)` 在 **`IDWriteFontSetBuilder2`** 上；`IDWriteFontSetBuilder1::AddFontFile` 收的是 `IDWriteFontFile*`。要路径加载就得先 `CreateFontFileReference` 再塞给 builder1。
3. 私有字体族名必须从字体本身读（`GetFamilyNames`），不能自己编，否则 `CreateTextFormat` 找不到。


## 14. 配色工具（2026-12-04）

`include/xgui/Palette.h` + `src/Palette.cpp`：给定一个主色，在 OKLab 里派生整套副色，附带 WCAG 对比度。

- `AccentPalette`：rest / hover / pressed / selected / subtle / border / disabled / onAccent / focusRing + 8 档 tint + 5 档 shade。
- `DeriveAccent(accent, surface)`（浅色）与 `DeriveAccentDark(...)`（深色），派生规则全部集中在 Palette.cpp，工具只是壳。
- `XGUIAccent`（tools/accent.cpp）：

  `XGUIAccent #0F6CBD` 打印色板与对比度；`--dark` 走深色；`--xml` / `--code` 直出 theme.xml 或 C++ 片段。
  对比度低于 3:1 / 4.5:1 会标注，禁用态不强制。

示例（#0F6CBD → surface #F3F3F3）：rest #0F6CBD(4.85:1)、hover #217ACE、pressed #005DAD、selected #BADBFF、subtle #DCF3FF、onAccent #FFFFFF(5.38:1)。
## 15. Fluent 2 规范对齐（2026-12-04）

对照 D:\studu\Microsoft_Fluent2_Design_System.txt（官方规范摘录，544 行），先落地了三块公共地基。

**阴影：key + ambient 双层**
- `ShadowTypes.h` 把 ShadowLayer / ShadowSpec 从 Renderer.h 抽出，多层结构本来就支持。
- `Elevation.h`：`Elevation(n, dark)` 与 `ElevationOnSurface(n, surface, dark)`。n 是环境阴影 blur 直径，取 2/4/8/16/28/64。
  - key：sigma 1、dy 0、浅色 14% / 深色 28%（n >= 28 时浅色 24%）。
  - ambient：sigma n/2、dy n/2、14%（高海拔 20%）。
- 彩色表面走规范的 luminosity equation：`L = 0.2126R + 0.7152G + 0.0722B`（0..255），
  key = `round(42 - 0.116L)%`，ambient = `round(34 - 0.09L)%`。白底约 12%，黑底约 42%。
- 主题 token 从 `shadow.<tier>.sigma/dy` 换成 `shadow.<tier>.n`（card 2 / hover 16 / overlay 28 / flyout 64）。
  旧的 sigma/dy 和 shadow.color 一并删掉——两层语义各有自己的 alpha，再叠一个外部颜色只会打架。

**字体：完整 type ramp**
- `Typography.h`：16 个角色，Caption2 10/14 … Display 68/92，Strong 只改字重。
- 主题里写成 `type.<role>.size/.line/.weight`，Pack 直接用内建表生成，避免两处抄数字。
- `Text::SetRole(TypeRole)`，默认 Body1；`SetSpec` 仍然可以整体接管。
- Text 的行盒现在由 lineHeight 决定，不再是字体自然的 1.2 倍行距。
- 基线不再用 0.75 行高硬估：取字体自身 ascent/descent，把字形在行盒里居中；查不到族名（图标字体等）才回落 0.75。
- 实测 16 个角色的行盒高度与规范完全一致（Caption2 14.0 … Display 92.0），已写进 rendercheck 回归。

**圆角：按档位 + 小尺寸自适应**
- `Shapes.h`：`EffectiveRadius(radius, w, h)`，任一方向 < 32 DIP 时圆角收到 2 DIP（规范原文"below 32 pixels"）。
- token 补 `radius.none/small/medium/large/xlarge/circle`，与规范的 None/Small/Medium/Large/X-Large/Circle 一一对应。
- Badge 从胶囊改成 4 DIP 圆角矩形，圆点仍是正圆；Tag 走 EffectiveRadius（高 22 → 2 DIP）。

**还没动（记着）**
- ~~动效曲线：高度过渡仍是线性~~ 已补，见 §16。
- 交互态方向：规范里通用是"越交互越深"，Windows 平台相反变浅。`DeriveAccent` 目前固定 Windows 风格，要加 platform 开关。
- ~~图标只有 Regular，缺 Filled~~ 已补，见 §17。
- 材质只有 solid，acrylic / mica / smoke 等 M5 的浮层再上。
## 16. 缓动曲线（2026-12-04）

`Easing.h` 给 CSS 那套 `cubic-bezier(x1,y1,x2,y2)`，曲线数值照 Fluent 2 motion tokens：

- 通用：`linear` / `easyEase` / `easyEaseMax`
- 减速（进场、悬停抬升、展开）：`decelerateMin/Mid/Max`
- 加速（退场、收起）：`accelerateMin/Mid/Max`

`CubicBezier::Eval(x)` 先牛顿迭代 4 次，再二分 10 次兜底，防止控制点外推导致导数趋零。精度 1e-5，一帧内不可见。

接线：
- `Control` 的高度过渡从"逐帧累加 step"改成"记住起点 + 已用时 + 曲线求值"。逐帧累加没法做非线性曲线，这是必须的结构改动。
- 默认曲线 `decelerateMid`（0,0,0,1），`SetElevationEase` 可换。
- 中途改向（从 A 卡移到 B 卡）时 `animFrom_ = level_`、计时清零，所以不会跳变——之前线性实现天然没这问题，换曲线后才必须显式处理。
- demo 的卡片抬升同样改成 from / elapsed / 曲线，160ms。

自检：rendercheck 对 9 条曲线逐点采样，校验端点 0/1 与全程单调，任何一条不单调直接 FAIL。

实测（时间进度 → 值进度）：decelerateMid y(0.25)=0.691、y(0.50)=0.890；accelerateMid y(0.25)=0.075。线性那一档仍是恒等，留给 Spinner 这类旋转。
## 17. Filled 图标第二套（2026-12-04）

规范里图标有两套主题：Regular 用于导航/操作，Filled 用于选中态和需要视觉重量的小图标。之前只挂了 Regular。

- `Renderer::LoadFontFile` 改成可挂多套私有字体（`privateFonts_` 族名 → 集合），Format() 按族名命中，不再假设"只有一个私有集合"。
  另加 `FamilyOfFile(path)`，因为族名由字体文件自报，代码里不该硬编码，只能靠文件路径回查。
- `IconSet` 两套码位表（`LoadJson` / `LoadJsonFilled`），`Glyph(name, cp, filled)`；Filled 查不到时回落 Regular，避免一半图标变豆腐块。
- `Icon::SetFilled(bool)`。字体文件走 token `icon.file.regular` / `icon.file.filled`（默认 icons.ttf / icons-filled.ttf），Filled 字体没加载时画 Regular。
- CMake POST_BUILD 顺带拷 `FluentSystemIcons-Filled.ttf` / `.json`。
- 注意：不要再用 `LoadedFontFamily()` 选字体——它返回"最近加载的那套"，加载的先后顺序会让 Regular 画成 Filled。一律按文件路径查。

**顺带修的旧账**
themecheck 里"160ms 的 80ms 时 level 应为 0.5"这条断言是线性的时代写的，换曲线后必然失败。改成对比 `ElevationEase().Eval(0.5)`，这样既验证曲线接线又验证时长。
---

## 18. M4 输入组件（11 个）

Fluent 2 里"输入"这一族是最难做对的：它同时踩到状态机、键盘、指针、焦点、过渡动画四件事。分三批推进，每批编译 + 截图 + 自检通过才往下走。

### 18.1 基类：交互接口
`Control` 之前只有 Measure / Arrange / Paint，是个纯画图的东西。M4 补上交互虚接口，全部带默认空实现，不打断已有组件：

- `Interactive()` —— 是否吃鼠标（HitAt 靠它筛）
- `CursorKind()` —— 0 箭头 / 1 手 / 2 插入光标
- `OnPointerDown / OnPointerUp / OnPointerMove(const Point&)`
- `OnKeyDown(int vk)` / `OnChar(wchar_t)`
- `OnActivate()` —— 点击或 Enter/Space 触发

分两个函数是有原因的：`OnPointerUp` 要坐标（Slider、Rating 需要落点），`OnActivate` 不要坐标（按钮、开关只要"被触发了"）。

### 18.2 第一批：Button / Link / Checkbox / Radio
- **Button** 四个变体 primary / secondary / subtle / transparent。变体只写差异 token，查不到就靠 `StyleSnapshot::HasKey` 回落到 `button.*` 基座。踩过坑：变体里只写了 `primary.bg`，代码却硬读 `button.bg` → 拿不到。改成先拼 `Prefix()+"."+suffix` 再退到 `button.suffix`。
- 焦点环统一 2px、外扩 2px，颜色 `button.focusRing`。
- **Checkbox** 20×20 方框，勾是两段 Line（DrawList 没有 path），indeterminate 一条横线，三态循环。
- **Radio** 20×20 圆。DrawList 只有单色 `Circle`、没有描边圆，所以圆环用"外圆画边框色 + 内圆画底色"叠出 1px，选中内点半径比 0.42。已选再点不取消（Fluent 行为），互斥由调用方负责。
- **Link** 悬停变浅 + 下划线。

### 18.3 第二批：Switch / Slider / Rating
- **Switch** 40×20 胶囊 + r7 滑块，on/off 位置用 decelerateMid 150ms 过渡，`Tick(dt)` 驱动。切向中途改向会重置起点，不会跳。
- **Slider** 轨道高 4、拇指 r10。`SetFromX` 把鼠标 x 归一化到 0..1，两端按拇指半径内缩所以拇指不会出界。拖动靠 `ControlState::Dragging` 位；键盘左右箭头 ±0.01、按住 Shift ±0.1。
- **Rating** 五颗星，`IndexAt(x)` 按 `starSize+gap` 反算落在第几颗。悬停只预览不落定，`OnPointerUp` 才写值并回调。
  - 踩坑：选中星用 Filled 字体、未选中星用 Regular 字体——两套字体码位不通用，拿 Filled 的族名去画 Regular 的码位，后两颗星直接变豆腐块。所以 Paint 里维护两个 `TextSpec`，按 on/off 选字体和码位。没配码位时回落 Unicode ★/☆ + Segoe UI Symbol。
- demo 侧补两处事件转发：拖动时 `WM_MOUSEMOVE` 把坐标发给 `pressedCtrl`，`WM_KEYDOWN` 把方向键发给 `focused`。

### 18.4 第三批（待做）：Input / Search / Spin / Field
Input 的文本编辑、光标闪烁、IME 组合输入是独立一大块，先做只读展示和焦点框，再决定是否上真编辑。

### 18.5 验收
- `XGUIThemeCheck` / `XGUIDamageCheck` / `XGUIRenderCheck` 全绿。
- 截图 `docs/screenshots/m4-input.png`（第一批）、`m4-toggle.png`（第一二批合页）。
- 新增 `tools/shot.ps1`：启动示例 → 置顶 → 发 F1/F2 → CopyFromScreen，省得每次手写一坨 Win32 互操作。注意必须用 `pwsh` 跑，Windows PowerShell 5.1 会把 UTF-8 当 ANSI 读，中文注释直接把引号搞坏。

---

## 19. 范围改按 WinUI Gallery 对齐（2026-12-04）

旧的 47 清单是照着 Fluent Web 组件库写的，和 WinUI 的实际控件有出入。改为以
`D:\dev\GitHubClone\WinUI-Gallery\WinUIGallery\Samples` 的页面为参照重新圈定，完整对照见 `docs/COMPONENTS.md`。

判据三条：能自绘、有交互语义、不依赖系统服务。按此剔除 130 个 Sample 里的 XAML 机制、系统集成、无障碍专题、材质与动效演示、布局面板五类。

### 19.1 顺带改的三件事（都是被真实操作顶出来的）

- **`Control::SetDirtyHook`**：任何控件状态变化都往宿主报一声，宿主在主循环末尾合并重绘。
  根源是 Radio 组互斥：点了 A 清掉 B，B 要等下次"碰巧"重绘才刷新，看着像卡了十秒。
- **`Control::HitBounds`**：命中范围与布局矩形解耦。AutoSuggestBox 的建议面板挂在控件下方，命中要走它。
- **`Control::FocusVisible`**：焦点框只在键盘导航时画。鼠标点进来糊一圈 2px 黑框既不合规范也难看。

### 19.2 本批控件

ToggleButton / RepeatButton / DropDownButton / SplitButton / ToggleSplitButton，
PasswordBox / NumberBox / AutoSuggestBox。

- **RepeatButton** 按住 600ms 后每 60ms 发一次，靠 `Tick` 驱动（`ControlState::Pressed` 一掉就停）。
- **SplitButton** 两段各自命中：`OnPointerDown` 记下按在哪段，`OnActivate` 再分派；右段背景单独画，避免圆角接缝出现直角。
- **NumberBox** 只吃数字/符号/小数点，上下箭头键 ±1 步。
- **AutoSuggestBox** 建议面板是内联的（不是真浮层），靠 `HitBounds` 收外点、`Tick` 里失焦自动收起。真浮层等 PopupHost。

### 19.3 踩坑：截图脚本的工作目录

`Start-Process` 不给 `-WorkingDirectory` 时子进程继承调用方的 CWD，图标字体是按相对路径 `icons.ttf` 加载的，
结果就是"图标全空、`fam` 也为空"。截图脚本已固定到 exe 目录。

## 20. 画廊导航（M4-c）

控件越堆越多，单页滚动已经没法逐项验收了。按 WinUI Gallery 的做法，左边一条导航，右边一页一类。

### 20.1 Nav 组件

`include/xgui/components/Nav.h` / `src/components/Nav.cpp`。竖排条目，行为极简：
`AddItem(text, glyph)` 加一行、`SetSelected(i)` 设定选中、`SetOnSelect(cb)` 回调、`IndexAt(p)` 命中。

- 选中行：浅蓝底（`nav.item.selected`）+ 左侧 3px accent 竖条（`nav.bar`），竖条上下各留 6px
- hover 行走 `nav.item.hover`
- 尺寸全部走 token：`nav.padX / padY / item.height / radius / bar.width / bar.inset / icon.size / gap`
- 宽度由宿主 `Arrange` 给死（画廊里是 220），高度撑满客户区

### 20.2 页面划分

| page | 页名 | 内容 | 快捷键 |
|---|---|---|---|
| 0 | 基础组件 | Text / Icon / Divider / Badge / Tag / Avatar / Skeleton / Spinner | F1 |
| 1 | 输入组件 | Button / Link / Checkbox / Radio / Switch / Slider / Rating / Input | F2 |
| 2 | 按钮家族 | ToggleButton / RepeatButton / DropDownButton / SplitButton / ToggleSplitButton | F3 |
| 3 | 字段家族 | PasswordBox / NumberBox / AutoSuggestBox | F4 |
| 4 | 选择与浮层 | ComboBox / Menu / MessageBar / Popover / ToolTip / Dialog | F5 |
| 5 | 结构与导航 | 占位（Breadcrumb / Pager / PipsPager / SelectorBar / TabView / NavigationView / TreeView） | F6 |
| 6 | 列表与滚动 | 占位（ListView / GridView / ScrollView） | F7 |

页标题和副标题由 `BuildHeader(title, sub)` 统一画：22px / 600 标题放在 y=36，12px 次要副标题在 y=72，
正文从 y=108 起。内容区 x 从 `g.contentX = 240` 起，宽 `g.contentW = client.w - contentX - 32`。

### 20.3 顺带的改动

- `WndProc` 的 F 键改成 F1..F7 一位一页（`VK_F1 + page`），不再写三目链
- `WM_MOUSEMOVE` 先给命中控件喂 `OnPointerMove`，再给 pressed 控件喂。Nav 的 hover 高亮靠这个
- `tools/shot.ps1` 的 `-Key` 表补齐 F4..F7，否则截不到后四页
- 页脚（foot）去掉了：页标题+副标题已经把"这页是什么"说清楚了，脚注只会和控件打架
- 窗口标题从 `· M3` 改成 `· 组件画廊`

### 20.4 还没做

页面之间可以切换了，但内容区还不能滚。输入页在 800 高下刚好铺满，再多两个控件就得靠 ScrollView（E 批）。

---

## 21. 选择与浮层（C 批，2026-12-04）

WinUI 这七个东西（ComboBox / MenuFlyout / Flyout / ToolTip / InfoBar / ContentDialog）本质上是同一个问题：
**一块不属于任何父级布局的矩形，要贴在某处、浮在所有东西上面、自己决定什么时候消失**。
所以先把地基做了，六个控件都只是往地基里填内容。

### 21.1 浮层地基：Popup / PopupHost

`include/xgui/Popup.h` + `src/Popup.cpp`。`Popup : Control` 只负责三件事：贴哪、多大、什么时候关。

| 能力 | 接口 |
|---|---|
| 贴哪 | `SetAnchor(rect)` / `SetPlacement(0下 1上 2右 3左)` / `SetGap(px)` / `SetFlip(bool)` 越界翻到对侧 |
| 多大 | 子类实现 `MeasurePopup(Renderer*, client)`；`SetMatchAnchorWidth` 跟锚点等宽；`SetMaxHeight` |
| 什么时候关 | `SetModal` / `SetDismissOnOutside` / `SetDismissOnEsc` / `SetOnClosed` |

`PlaceTo` 统一算位置：没有锚点就居中（对话框用这条），贴边时夹进客户区留 8px 边距。
`PopupHost` 是单例栈，管 Open/Close/Detach/Relayout/命中/键盘/Paint，并把脏区通过 `SetInvalidateHook` 报给宿主。

两个语义容易做错，记一下：

- **点外面只关最上面一层**，不是全关。多级菜单才有正确的收手感。
- **点回 owner 不算"点外面"**。`PointerDown` 里若最上层 Popup 的 `Owner() == hitControl` 就返回 false，
  把这次点击让给 owner 自己处理——ComboBox 的"点一下开、再点一下关"就是靠这个，否则会关了又立刻开。
- 模态浮层期间 `ModalBlocking` 挡掉下层命中；有浮层时键盘事件不外泄，Esc 兜底关顶层。

**theme 继承是个坑**：`PopupHost::Open` 里必须 `p->AttachTheme(p->Owner()->GetTheme())`。
否则 `Control::Style()` 在 `theme_ == nullptr` 时返回空快照、连 `OnStyleChanged()` 都不调，
颜色全是未初始化值——表现就是"浮层打开了但什么都看不见"。

### 21.2 阴影：D2D 效果链路没跑通

浮层卡片的投影本来想走 `dl.Shadow(rect, radius, renderer.AddShadow(spec))`。
实测这条链路**完全画不出东西**：alpha 调到 1.0 全黑仍然不可见。给 `Gfx.cpp` 的
`CreateEffect(CLSID_D2D1Shadow)` 加了失败日志分支，日志也没落到预期位置，原因仍未定位。

当前替代方案：`Popup::PaintCard()` 自绘投影——8 层同心圆角矩形，
`grow = spread * pow(t, 1.4)`、`alpha = shadowAlpha * pow(1-t, 1.2) + 0.006`，
参数 `shadowSpread = 11 / shadowAlpha = 0.13 / shadowOffset = 3`。
1:1 下边缘足够柔和，放大 3 倍能看出轻微台阶。**D2D 阴影系统本身仍是未结的账**，等后面统一查。

### 21.3 六个控件

| 类 | 要点 |
|---|---|
| `Menu` | 文本/图标码位/右侧快捷键/勾选/危险项/禁用/分隔线；`AddItem` `AddToggle` `AddSeparator`；上下键移动高亮（跳过分隔线）、回车落定、Esc 关 |
| `ComboBox` | 内部持 `unique_ptr<Menu>` 当下拉；上下键不展开也能换选中；回车/空格展开收起；`SyncDrop` 在条目变化时关掉重建 |
| `MessageBar` | 四态 Info/Success/Warning/Error，左侧 3px 状态竖条 + 状态图标 + 标题/正文 + 可选操作 + 关闭 × |
| `ToolTip` | 深色卡片 `0xF0101010` + 12px 白字 + 圆角 4；默认不响应外点和 Esc |
| `Dialog` | 模态 = 遮罩 `0x4D000000` + 居中卡片（默认 400 宽）+ 标题 18/600 + 正文 + 按钮条；Enter 主操作、Esc 取消 |
| `Popover` | 通用容器，`SetContent(unique_ptr<Control>)` 持有内容、`SetCardWidth`、`SetPadding`，内容自己量高 |

token 在 `packs/fluent2/Pack.cpp` 里新增六组：`popup.*` / `menu.*` / `combo.*` / `bar.*` / `tooltip.*` / `dialog.*`。

### 21.4 画廊第 5 页

`BuildOverlay()`，一屏装下：三个 ComboBox（每周 / 未选择 / 禁用）+ 一个"更多操作"菜单
（图标、快捷键、勾选、分隔线、红色"删除"、禁用"高级设置"）+ 四态 MessageBar +
Popover（快捷设置）+ Dialog（删除项目…）。整页高度刚好卡在 721 的客户区里。

接入点：`Paint()` 末尾 `PopupHost::Instance().Paint(...)`；`Build()` 开头 `Attach` + 清浮层；
WndProc 的 MOUSEMOVE / LBUTTON / KEY / CHAR 都把 `PopupHost` 排在页面控件之前。
ToolTip 靠宿主计时：命中变化关掉旧 tip 并归零 `tipWait`，主循环累加超过 0.7s 且没有别的浮层时才弹。

MessageBar 的关闭 × 已接真逻辑：记下被关掉的下标，延迟重建整页（不能在控件自己的回调里
析构自己，`Build()` 一律推到主循环做）。

### 21.5 还没做

- 内容区仍不能滚，第 5 页已经卡满，再加东西必然溢出
- 浮层动画（现在都是瞬开瞬关，没接 `Animate`）
- `Popup` 还没接无障碍（弹层打开时焦点转移/朗读）
- 阴影那条丢失的链路