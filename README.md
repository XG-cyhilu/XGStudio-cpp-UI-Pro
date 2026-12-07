# XGStudio-cpp-UI-Pro

Windows 桌面 UI 控件库。Direct2D 1.1（`ID2D1DeviceContext` + D3D11 + DXGI + DirectComposition）
全自绘，不依赖 WinUI/XAML，一套核心里放两套设计语言：Microsoft Fluent 2 与 Google MD3，
两边平级、可整包不链接。

严格按 Fluent 2 做像素级对齐：1px 描边吸设备像素中心、Type Ramp 16 档、Elevation 的
key + ambient 双层阴影、cubic-bezier 真解曲线、Mica / MicaAlt / Acrylic 材质。

![组件画廊](docs/screenshots/m4-nav.png)

## 三条底线

1. **核心零默认**。库本体不内置任何设计值，只提供机制。`packs/fluent2` 是可选预设，
   删掉它核心照样能编译能跑。
2. **全部由使用者调节**。颜色、圆角、高度、阴影、动效、字体都能改，且能在运行时改。
3. **性能是硬指标**。脏区重绘 + 跨帧保留场景位图 + 阴影预烘 + 命令层，不允许为了
   省事退化成全量重绘。

## 现在有什么

控件状态跟着 WinUI Gallery 走，逐项清单在 [`docs/plan/Controls.md`](docs/plan/Controls.md)
（86 项：完成 27、部分 11、待做 48）。已经能用的部分：

| 分组 | 内容 |
| --- | --- |
| 地基 | Text / Icon（10296 个官方图标码位）/ Divider / Badge / Tag / Avatar / Skeleton / Spinner / Border / Image |
| 按钮与输入 | Button 四变体 / ToggleButton / RepeatButton / DropDownButton / SplitButton / ToggleSplitButton / AppBar / Checkbox / Radio / Switch / Slider / Link / Input / PasswordBox / NumberBox / AutoSuggestBox |
| 选择与浮层 | ComboBox / Menu / Popover / Dialog / ToolTip / MessageBar / ColorPicker / DatePicker / TimePicker / CalendarFlyout |
| 容器 | ScrollView / VirtualList（12,000 项 8 个实例）/ VirtualStack（任意控件树虚拟化）/ **SectionPage**（整页即虚拟列表） |
| 布局 | **Panel** 父子布局地基 + StackPanel / Grid（Pixel/Auto/Star + 跨行跨列）/ WrapPanel / Canvas / MasonryPanel / FlexPanel |
| 材质 | Mica / MicaAlt 烘焙 + Acrylic 实时快照，深浅两套 |

## 构建

要求 Visual Studio 2022（MSVC 19.4x）、CMake 3.20+、Windows 10/11。
不需要 vcpkg，全部是系统库（`d2d1 d3d11 dxgi dwrite dcomp dwmapi windowscodecs imm32`）。

```powershell
cmake -S . -B .build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build .build
```

产物：

| target | 是什么 |
| --- | --- |
| `xgui` | 静态库（`-DXGUI_BUILD_SHARED=ON` 出 DLL） |
| `xguifluent2` | Fluent 2 预设包，独立编译单元 |
| `XGUIGallery` | 组件画廊，十一页，F1–F10（第 11 页用 F11 或侧栏）切页 |
| `XGUIDemo` | 卡片网格 + 悬停抬升的最小演示 |

选项：`XGUI_BUILD_SHARED` / `XGUI_BUILD_DEMO` / `XGUI_STATIC_RUNTIME`（`/MT`）。

**图标字体是可选的**。官方字体不在仓库里，构建时从
[`fluentui-system-icons`](https://github.com/microsoft/fluentui-system-icons) 拷贝：

```powershell
cmake -S . -B .build -G Ninja -DXGUI_FLUENT_ICON_DIR=D:/dev/GitHubClone/fluentui-system-icons/fonts
```

不给也行，`Icon` 会回落到 `Segoe MDL2 Assets` / UI Symbol，只是字形风格不一致。

## 五分钟上手

库只管三件事：把窗口接上渲染器、把控件挂上主题、每帧收集命令再画。

```cpp
#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"
#include "xgui/components/Button.h"

using namespace xgui;

Renderer r;
r.InitWindow(hwnd);            // DirectComposition 合成交换链，per-pixel alpha

Theme theme;
ApplyFluent2(theme);           // 只写 Origin::Preset，xml 和代码都能覆盖

Button btn;
btn.AttachTheme(&theme);
btn.SetText(L"确定");

DrawList dl;
// 每帧：
dl.Reset();
btn.Measure(Size{ r.ClientRect().w, 1e6f }, &r);
btn.Arrange(Rect(24.f, 24.f, 96.f, 32.f));
btn.Paint(r, dl, btn.Style());
r.Draw(dl, r.ClientRect());
r.Present();
```

控件不碰设备上下文，只往 `DrawList` 里塞 POD 命令（`Cmd { op, a, b, f[8], color }`）。
文本、阴影位图、画笔、圆角几何、effect 实例全部按句柄缓存，帧循环里不创建 COM 对象。

## 主题：预设 < xml < 代码

同一 token 三处可写，取值按 `Origin::Preset(0) < Origin::Xml(1) < Origin::Code(2)`
分级，同源内后写覆盖先写。代码声明过的 token，xml 再改会被压制并告警一次。

```xml
<!-- theme.xml 放 exe 旁边即生效 -->
<theme>
  <set name="card.radius" value="12"/>
  <set name="accent.base" value="#0F6CBD"/>
  <dark>                        <!-- 深色单独换色，几何与字号共用上面那份 -->
    <set name="surface.base" value="#202020"/>
    <set name="surface.card" value="#2B2B2B"/>
  </dark>
</theme>
```

控件在样式版本变化时生成不可变快照（`StyleSnapshot`），绘制期只读快照，不在帧里查表
或比字符串。改 xml 支持热重载，整树标脏即可。

主色可以派生出整套副色，并顺带算 WCAG 对比度：

```powershell
.\XGUIAccent "#0F6CBD" --xml    # 或 --dark / --code
```

## 目录

```
include/xgui/            公开头：Renderer / DrawList / Control / Theme / Style / Popup / Elevation …
include/xgui/components/ 各控件头
src/                     渲染器、命令执行、文本、阴影、主题、配色、缓动
src/components/          控件实现，一个控件一个编译单元
src/Materials/           Mica / MicaAlt / Acrylic 的输入与烘焙
packs/fluent2/           Fluent 2 预设包（Origin::Preset）
demo/                    XGUIDemo 与 XGUIGallery
tools/                   离屏自检与截图脚本
docs/                    设计文档、计划、截图
```

## 自检工具

这个项目没有单元测试框架，取而代之的是一组"能自己跑、能断言、能出图"的可执行文件。
改完代码先跑一遍，比肉眼盯窗口快。

| 工具 | 干什么 |
| --- | --- |
| `XGUIRenderCheck` | 离屏画一帧出 PNG；同时校验 Type Ramp 行盒、圆角规则、曲线端点与单调性 |
| `XGUIDamageCheck` | 逐帧比对"局部重绘"与"整帧重绘"，逐像素必须一致 |
| `XGUIThemeCheck` | 35 项断言：级联优先级、xml 覆盖、代码压制告警、热重载、坏 token 隔离 |
| `XGUISectionProbe` | 离屏 40 段，验证虚拟化实例数恒定为视口容量、锚点换算正确 |
| `XGUILayoutCheck` | 71 条布局断言：StackPanel / Grid 轨道与跨列 / WrapPanel 换行 / Canvas 原点 / Flex 居中·grow·换行 / Masonry 最矮列 / 嵌套坐标 |
| `XGUIStructureCheck` | 41 条结构断言：Expander 折叠/展开高度与顶开兄弟、BreadcrumbBar 折叠不越界、SelectorBar 胶囊落位与等宽、禁用不接指针 |
| `XGUIAccent` | 配色派生与对比度标注 |

全部不创建窗口，在 CI 或无桌面环境下也能跑。画廊另有环境变量驱动的离屏截图与帧耗时
基准（`XGUI_SHOT_HIDDEN=1` 连窗口都不显示）：

```powershell
$env:XGUI_SHOT_PAGE='2'; $env:XGUI_SHOT_HIDDEN='1'; $env:XGUI_SHOT_BENCH='200'
$env:XGUI_SHOT_BENCH_FILE='.build\bench.txt'
.\XGUIGallery.exe
# page=2 controls=4 frames=200 avg=4.1ms worst=18.8ms draw=3.1ms build=1.1ms ...
```

## 已知边界

诚实写在这里，免得别人踩进来才发现：

- **布局还没到"约束求解"这一档**。`Panel` + StackPanel / Grid / WrapPanel / Canvas /
  MasonryPanel / FlexPanel 可用，RelativePanel（相对约束）、Viewbox、
  VariableSizedWrapGrid 还没有；Flex 没有 shrink，Grid 的 auto 与星混合时是近似分摊。
  子控件也没有通用的对齐属性，只有 Grid 的 `SetCellStretch` 和 Flex 的 `SetAlign`。
- **无障碍只有元数据**（role / name / value / state / rect），UIA Provider 还没接。
- **TabView / TreeView / CommandBar / GridView / FlipView 未做**，清单里只要标"待做"
  就真的没有。
- **Expander 高度动画要父容器是 `Panel`**：折叠/展开过程中它每帧调
  `Panel::InvalidateChildLayout` 逐层往上重排，中间夹一个 `ScrollView` 或 `Canvas`
  就断了（前者不是 `Panel`），那里的内容高度不会跟着更新。
- **BreadcrumbBar 折叠只是 `…` 标记**，还没有 WinUI 那种"点省略号弹出被折叠项"的浮层。
- **TextBlock 只有单行省略**，多行 `maxLines` 截断没做；Image 没有 NineGrid。
- 浮层阴影有一小段历史：D2D 的 `CLSID_D2D1Shadow` 链路上没跑通，`Popup` 现在是八层
  同心圆角自绘投影，1:1 下够用，放大三倍能看出台阶。

## 文档

- [`docs/plan/README.md`](docs/plan/README.md) —— 现状底座、完成标准、工程要求、已知坑
- [`docs/plan/Controls.md`](docs/plan/Controls.md) —— 86 项控件逐项状态
- [`docs/plan/Consistency.md`](docs/plan/Consistency.md) —— 所有控件共用的状态/绘制规格与体检表
- [`docs/plan/Containers.md`](docs/plan/Containers.md) —— 滚动与虚拟化的设计
- [`docs/plan/Layout.md`](docs/plan/Layout.md) —— Panel 与六个布局面板、滚动容器的轴
- [`docs/plan/Materials.md`](docs/plan/Materials.md) —— Mica / Acrylic 的配方与参数
- [`docs/PLAN.md`](docs/PLAN.md) —— 更早的设计文档：定位、接口约定、决策记录
- [`docs/plan/Changelog.md`](docs/plan/Changelog.md) —— 变更记录

## 许可

Apache License 2.0，见 [`LICENSE`](LICENSE)。
