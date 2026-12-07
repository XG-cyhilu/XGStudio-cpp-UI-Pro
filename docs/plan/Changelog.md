# 变更记录

| 日期 | 变更 |
| --- | --- |
| 2026-12-05 | 重写：按 WinUI Gallery 全量 86 项重排，状态对齐到当前代码，补 M6–M12 与 Layout 前置条件 |
| 2026-12-05 | 组 A（1–18）全部完成：新增 AppBarButton / AppBarToggleButton / AppBarSeparator / ProgressRing / ProgressBar，补弧线/旋转绘制能力，画廊支持滚动。RatingControl 当日按用户要求整体移除 |
| 2026-12-05 | 组 B（19–26）全部完成：补位图管道（WIC 到 `Op::Bitmap`）、新增 Border / Image、TextBlock 加单行省略、图标按 ink 居中、新建图标总览页（10296 个 / 分页 / 搜索 / 点击复制） |
| 2026-12-05 | 浮层打磨：AutoSuggestBox 建议面板改为 overlay 层绘制、滚动时收起浮层、浮层退场动画、SplitButton 分割线贯穿全高 |
| 2026-12-05 | 按钮三态：hover 整体加深 8%、按下字色变浅、底边单独加深一档；主按钮按下改为 `#0E5290` |
| 2026-12-05 | 浮层进场拆成两种：菜单整块滑入、下拉框绕横中线展开；下拉框时序收紧到 120/80ms 走对称 S 曲线 |
| 2026-12-05 | 浮层投影下移（菜单 12 / 对话框 16 / 提示 8），`Popup::SetShadowOffset` 可调 |
| 2026-12-05 | 计划文档拆分为 `docs/plan/` 下的 README / Controls / Milestones / Changelog / Materials |
| 2026-12-05 | 材质落地：Mica / MicaAlt / Acrylic 三条烘焙链、`Op::Backdrop`、Popover 挂 Acrylic、整窗 Mica、`WM_ACTIVATE` 去饱和 |
| 2026-12-05 | 深色主题：`ApplyFluent2Dark` 覆盖全部颜色 token（WinUI Dark 取值），Pickers / flyout 补齐缺失 token；画廊加设置页（深浅色 / 窗口底三档 / Acrylic 开关），顺手把一批硬编码颜色改成 token |
| 2026-12-05 | 材质返工：整条链收敛成 blur + CrossFade 向 tint 淡入（Blend 的 LUMINOSITY / COLOR 全删，前者在深色高饱和壁纸上 clip 成脏色、后者压暗画面、两者都不吃输入 alpha）；sigma 按宽度 / 24 换算（9 → 27，"看不清壁纸轮廓"的关键）；Mica 权重 0.85 / 0.88、MicaAlt 0.75 / 0.82、Acrylic 0.55 / 0.72；噪点从烘焙图挪到绘制期 1:1 平铺；Acrylic blurSigma 15 → 28 |
| 2026-12-05 | 容器：新增 `ScrollView`（视口裁切 + PushTranslate + 55ms 指数平滑 + overlay 滚动条 4→8px 可拖可翻页）与 `VirtualList`（数据驱动、按视口定槽位、回收最远行、`LiveRows` 验收实例数）；补 `Control::OnPointerLeave` 让容器收回悬停态；`Renderer::TextEpoch` 解决文本句柄重号；画廊第 6 页接入 12,000 项列表与实时读数 |
| 2026-12-05 | 控件级虚拟化：新增 `VirtualStack`（item 是任意控件树，按可见区间创建/回收、变高实测 + 前缀和、按 kind 分池、逐层转发指针与 Tick、`SetContentHeight` 回填滚动条）与 `StackPanel`（组 F 45，垂直/水平 + gap + 卡片底，拥有子控件）；`ScrollView` 改为拥有内容，滚轮先问内容再自己滚；画廊新增第 9 页「虚拟滚动」（60 块混合内容，实例数恒定 4-5） |
| 2026-12-06 | 深色修复：`Theme` 支持 xml 的 `<dark>` 块（深色时盖住浅色 xml，切回自动失效，`Theme::SetDark`）；`theme.xml` 给 `surface.base / card / accent / shadow` 单独写深色值——之前纯色窗口底被浅色 xml 钉住，整窗发白、白字叠白底 |
| 2026-12-06 | 页面级虚拟化：新增 `SectionPage`（ScrollView + VirtualStack，一页 = `Entry` 数组，每节 = 标题 + 说明 + 任意控件树，滚出视口即不存在）；`StackPanel` 补 `SetChildFixedMain` / `SetChildCrossCenter`；画廊第 2 页整体迁到 section 数组，整页高度计算跳过 `pinned`；新增离屏自检 `XGUISectionProbe`（40 段，实例数恒 7-8） |
| 2026-12-06 | 父子布局：新增 `Panel` 基类（拥有子控件、主题整棵树灌、递归 Measure/Arrange/Paint、指针往最内层钻、Tick 连动画一起推），`StackPanel` 改为继承它；新增 `Grid`（Pixel/Auto/Star 三档轨道 + 跨行跨列 + `SetCellStretch`）、`WrapPanel`（自动换行）、`Canvas`（SetPosition 绝对定位）；`Grid` 的 auto 行高改为"按列宽重量一遍"，否则换行内容会溢出；新增 `XGUILayoutCheck`（45 条数值断言 + `layout.png`），画廊第 6 页填成四容器对照 |
| 2026-12-06 | 性能：绘制命令按包围盒剔除脏区外内容、`Paint` 跳过脏区外控件、阴影只烘可见区；宿主滚动改为按帧追目标（50ms 时间常数），滚轮不再一次瞬移 72 DIP；阴影缓存 96→320、文本布局 2048→8192；bench 拆分 draw/build/backdrop/execcmds/enddraw 并加滚动压测开关 |
| 2026-12-06 | 布局补齐：新增 `MasonryPanel`（瀑布流，最矮列优先，列宽给死或按列数均分）与 `FlexPanel`（grow / basis / justify / align / wrap，无 shrink）；`Panel` 基类加 `SetCard(on, radius)`；`ScrollView` 支持 `ScrollAxis::X / Y / Both` 三档轴（横向条贴底、两根条互不重叠、纵向滚不动时滚轮转横向）；`Control` 加 `ScrollOffsetX()`，`ScreenBounds` 两轴一起折算；`layoutcheck` 断言 45 → 71；画廊第 6 页补 Masonry / Flex / 横向滚动三张卡，整页塞进 ScrollView |
| 2026-12-06 | 修回归：性能优化里的脏区剔除拿**内容坐标**（滚动容器 `PushTranslate` 之前）和窗口脏区比，长页面下半截的 y 上千被判成窗口外整段剔掉——表现是滚到底一片空白、Masonry 卡只画出前六个。`ExecuteCmds` / `PrebakeShadows` 改为跟变换栈累加平移，按变换后的包围盒判交；`ResetFrameStats` 补清 `cmdsSkipped`；`XGUIRenderCheck` 加断言（平移后可见的命令必须留、真窗口外的必须剔） |
| 2026-12-06 | 结构三件套（33–35）：`Expander`（header 44 整行可点、chevron -90°→0°、内容高度指数动画、折叠时不吃点击不计布局；首帧前设初值直接到位不播动画）、`BreadcrumbBar`（末项加粗不可点、分隔符 `›`、超宽折叠时先保首项再拿剩余宽从尾部填、极端窄只留「… › 末项」且一律截宽不越界）、`SelectorBar`（一块胶囊整体平移 + 变宽，tau 45ms；支持等宽模式）。配套 `Panel::InvalidateChildLayout(Control*)`：子控件自己改期望尺寸后逐层向上冒泡重排，只丢这一个子控件的缓存，兄弟仍命中缓存。新增离屏自检 `XGUIStructureCheck`（36 条断言 + `structure.png`）；画廊加第 11 页「折叠与路径」 |
| 2026-12-07 | 控件横向一致性：`Control` 新增 `Disabled()` / `AcceptsPointer()` / `DrawFocusRing()`，宿主命中统一跳过禁用控件（之前画廊里 20 个禁用控件全都还能点），`Tab` 焦点顺序也跳过禁用；`Expander` / `BreadcrumbBar` / `SelectorBar` / `Nav` / `Tag` 补齐禁用拦截、悬停淡入（走基类 `HoverT()`）、焦点环与手型光标；新增 `detail::DisabledForeground(dark)` 收口禁用色。体检表与统一规格写进 `docs/plan/Consistency.md`，`XGUIStructureCheck` 36 → 41 条 |
| 2026-12-07 | 渲染层 1px 吸附：`ExecuteCmds` 里线状 `FillRect`（min 边 ≤ 1.5）四边圆到设备像素并保底 1 设备像素，`Line` 在 1px 时四端点吸到像素中心，和原有的 `StrokeRound` / `Underline` 用同一个 `SnapEdge`；125% / 150% 缩放下分隔线、chevron、进度条不再跨半像素糊成灰带 |
| 2026-12-07 | 悬停收尾：`SplitButton` 的 `DropBg(bool,bool)` 改成 `DropBgT(float,float)`，新增 `dropMix_` 做两段之间的横向重心（150ms 内 90ms 交叉淡变），指针从主段移到下拉段是交叉淡出淡入而不是一块灭一块亮，离开控件重心收回主段；`ToggleSplitButton` 选中态同步走连续叠加；`Menu` 项底色乘 `HoverT()`（整张菜单淡入，换项仍瞬切跟手） |
| 2026-12-07 | 布局三件：新增 `Viewbox`（子控件按原始 DIP 量、原始 DIP 排，绘制时整体套缩放，字号/圆角/1px 描边一起缩；Stretch 四档；量内容时遇到"把无限可用原样报回来"的子控件会换有界宽重量一次）；`Grid` 补轨道 min/max（`SetColumnSize` / `SetRowSize`，星轨被夹住后余量迭代再分，`*,max=200,*` 不留空缝）；新增 `Spacing.h` 间距令牌（2/4/8/12/16/24/32）。配套修 `StackPanel` 在无限可用宽下把 1e6 当自己宽度还回去的问题；`ExecuteCmds` / `PrebakeShadows` 的剔除改为跟踪累积缩放（`XForm` 带 sx/sy），否则缩放层里的内容会被误剔 |
| 2026-12-07 | `Avatar` 补位图头像（`SetSource`，懒加载 + 圆形/圆角蒙版裁切，位图优先于缩写与图标）；画廊第 0 页加位图头像对照、第 5 页加 Viewbox 与 Grid min/max 两张卡；`demo/assets/avatar.png` 由 CMake 拷到 exe 旁；`ScrollView` 在滚动后按最后指针位置给内容补发一次 move，行 hover 不再留在旧行上；`XGUILayoutCheck` 71 → 84 条 |
| 2026-12-07 | 窗口壳四件（36–39）：`TitleBar`（图标 + 标题 + 副标题 + 返回键 + 三系统键，字形全用 `Line` 画不依赖图标字体，暴露 `ButtonRect` / `IsDragArea` 把按钮区和拖拽区切给宿主）、`AppWindowTitleBar`（静态辅助：去系统标题栏 + `WM_NCCALCSIZE` 补边，最大化时不溢出屏幕）、`PagerControl`（7 页以内全列，多了首末常驻 + 当前页左右各一页 + 省略号，断开只剩一页时直接列出）、`PipsPager`（圆点 + 箭头，当前页 1.5 倍宽胶囊，超一屏按当前页居中开窗）；主题补 `titlebar.*` / `pager.*` / `pips.*` 深浅两套 token；画廊加第 12 页「窗口与分页」，`XGUI_TITLEBAR=1` 可切自绘边框模式（客户区顶上真挂一条 TitleBar，内容整体下移 32）；`XGUIStructureCheck` 41 → 72 条 |
| 2026-12-07 | 导航三件（40 / 41 / 43）：`TabView`（继承 `Panel`，标签栏 + 内容区，未选中的内容摆成空矩形所以不画也不吃点击；底部强调条、可关、可新建、拖着重排、溢出横向滚并自动滚到选中项）、`MenuBar`（一排菜单名字，打开期间横移换项直接换菜单，`fill` 回调委托菜单内容）、`CommandBarFlyout`（`AppBarButton` compact 横排，放不下时尾巴收进 `…`，点开是 `Menu`）；主题补 `menubar.*` / `tabview.*`；第 12 页补三张卡；`XGUIStructureCheck` 72 → 89 条 |
