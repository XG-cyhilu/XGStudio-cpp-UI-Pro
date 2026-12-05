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
| 2026-12-05 | 材质两处修正：染色权重从 Flood alpha 改到 CrossFade（原来 Blend 不吃 alpha，`tintOpacity` / `luminosityOpacity` 全废，Acrylic 看起来"没效果"）；噪点从 640 宽烘焙图挪到绘制期 1:1 平铺（原来被放大 1.7 倍，颗粒过粗）；Acrylic 模糊 sigma 15 提到 28 |
