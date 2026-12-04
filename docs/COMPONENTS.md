# 组件范围（按 WinUI Gallery 对齐）

以 `D:\dev\GitHubClone\WinUI-Gallery\WinUIGallery\Samples` 的页面为参照，重新圈定"该做哪些控件"。
判据三条：**能自绘**（不需要 XAML/系统控件）、**有交互语义**（不是纯样式演示）、**在我们的渲染器里做得出来**（不依赖系统服务）。

---

## A. 已完成

| Sample | 我们的类 | 状态 |
|---|---|---|
| TextBlock / Typography | `Text` | M3 |
| IconElement / Iconography | `Icon` | M3（Regular + Filled 两套） |
| Line | `Divider` | M3 |
| InfoBadge / Badge | `Badge` | M3 |
| —（Fluent Tag） | `Tag` | M3 |
| PersonPicture | `Avatar` | M3 |
| —（骨架屏） | `Skeleton` | M3 |
| ProgressRing | `Spinner` | M3 |
| Button | `Button`（4 变体） | M4 |
| HyperlinkButton | `Link` | M4 |
| CheckBox | `Checkbox` | M4 |
| RadioButton | `Radio` | M4 |
| ToggleSwitch | `Switch` | M4 |
| Slider | `Slider` | M4 |
| TextBox | `Input` | M4（选区 / 剪贴板 / IME） |
| ToggleButton / RepeatButton / DropDownButton / SplitButton / ToggleSplitButton | 同名 | M4 |
| PasswordBox / NumberBox / AutoSuggestBox | 同名 | M4 |
| ComboBox | `ComboBox` | M4 |
| MenuFlyout | `Menu` | M4 |
| Flyout / Popup | `Popover` + `Popup` / `PopupHost` | M4 |
| ToolTip | `ToolTip` | M4 |
| InfoBar | `MessageBar` | M4（四态） |
| ContentDialog | `Dialog` | M4（模态 + 遮罩） |

## B. 输入族补齐（8 个，已完成）

| Sample | 我们的类 | 说明 |
|---|---|---|
| ToggleButton | `ToggleButton` | Button + Checked 外观 |
| RepeatButton | `RepeatButton` | 按住连发（600ms 后每 60ms 一次） |
| DropDownButton | `DropDownButton` | 文本 + 尾部下箭头 |
| SplitButton | `SplitButton` | 主段 + 下拉段，两套回调 |
| ToggleSplitButton | `ToggleSplitButton` | 下拉段切换 Checked |
| PasswordBox | `PasswordBox` | Input 的密码模式 + 明文切换 |
| NumberBox | `NumberBox` | Input + 上下步进（替代原计划的 Spin） |
| AutoSuggestBox | `AutoSuggestBox` | Input + 建议列表（需要浮层命中/外点关闭） |
| TimePicker | `TimePicker` | 时/分两列滚动浮层 `TimeFlyout` |
| DatePicker | `DatePicker` | 月历网格浮层 `CalendarFlyout`，翻月自动跨年 |
| ColorPicker | `ColorPicker` | 8 色相 × 5 明度 + 中性灰色板 `ColorFlyout` |

## C. 选择与浮层（6，已完成）

ComboBox（下拉列表）、MenuFlyout（`Menu`）、Flyout/Popup（`Popover`）、ToolTip、InfoBar（`MessageBar`）、ContentDialog（`Dialog`）。

浮层地基 `Popup` / `PopupHost`（`include/xgui/Popup.h`、`src/Popup.cpp`）：
贴上/下/左/右四种贴法、越界自动翻面、可跟随锚点宽度、可限高、模态遮罩、点外部关闭、
Esc 关闭、键盘不外泄、从 owner 继承 theme。阴影走 `Popup::PaintCard()` 自绘 8 层投影。

已知欠账：`dl.Shadow()` 的 D2D 效果链路实测画不出来（原因未定位），现用近似投影替代。

## D. 结构与导航（8）

Expander（`Accordion`）、BreadcrumbBar、PagerControl、PipsPager、SelectorBar、TabView、NavigationView、TreeView。

其中 `Nav`（2026-12-04 已做）不是 WinUI 的 NavigationView，而是给画廊自己用的左导航条：
竖排条目 + 选中项浅蓝底 + 3px accent 竖条，宽度由宿主给死。NavigationView 的折叠、Top/Bottom 模式、
Settings 入口仍然按 C/D 批排期。

## E. 列表与滚动（3）

ListView、GridView（共用 `List` 的虚拟化）、ScrollView（滚动容器 + 滚动条）。

## F. 重型 / 延后

CalendarView、DatePicker、TimePicker、ColorPicker、Chart、TableView、FlipView（Carousel）、SplitView（Drawer）、TeachingTip、SwipeControl、PullToRefresh、SemanticZoom、AnnotatedScrollBar。

## G. 明确不做

- **XAML 机制**：Binding、Templates、XamlResources、XamlStyles、XamlUICommand、StandardUICommand、CustomXamlConditionals、XamlCompInterop、SampleCode、ScratchPad。
- **系统集成**：AppWindow、AppWindowTitleBar、Windowing、WebView2、MapControl、MediaPlayerElement、CaptureElementPreview、Sound、StoragePickers、Clipboard（我们自己实现了剪贴板，不需要页面）、AppNotification、BadgeNotificationManager、JumpList、ContentIsland。
- **无障碍专题**：AccessibilityColorContrast / Keyboard / ScreenReader —— 是规范检查项，不是控件；我们的落点是 `A11yInfo` + 键盘可达。
- **材质与动效演示**：Acrylic、SystemBackdrops、SystemBackdropElement、ThemeShadow、Composition、ConnectedAnimation、ImplicitTransition、ThemeTransition、PageTransition、ParallaxView、AnimatedIcon、AnimatedVisualPlayer、EasingFunction —— 能力已进 token / `Easing.h`，不单独出控件。
- **布局面板**：Border、Canvas、Grid、StackPanel、WrapPanel、RelativePanel、LayoutPanel、Viewbox、VariableSizedWrapGrid、Spacing、Shape、Geometry、RadialGradientBrush —— 属于布局引擎与渲染能力，单列课题，不混进控件清单。当前用手工 Arrange，等控件铺到 40+ 再决定要不要上布局引擎。

---

## 与旧 47 清单的差异

- **改名对齐**：Searchbox → `AutoSuggestBox`（它才是搜索建议的完整形态）；Spin button → `NumberBox`；Progress bar 保留我们自己的名字。
- **新增**：ToggleButton、RepeatButton、DropDownButton、SplitButton、ToggleSplitButton、PasswordBox、PagerControl、PipsPager、SelectorBar、ScrollView。
- **移出**：Image（要 `DrawBitmap` + 资源句柄，等渲染层补）、Carousel（等 ScrollView）、Tag picker（等 Popover）、Toast（等窗口级浮层）。
