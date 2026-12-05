# 材质：Mica 与 Acrylic

> 对应清单第 58–60 项。本文只讲这两块，因为 solid 已经是控件现状、smoke 已经是
> `Popup::Scrim()` 那道遮罩，两者不进材质系统。

## 1. 范围

| 材质 | 作用位置 | 输入 | 刷新频率 |
| --- | --- | --- | --- |
| Mica / Mica Alt | 窗口基础层，一层，铺满客户区 | 桌面壁纸 | 壁纸变、主题变、窗口激活态变 |
| Acrylic | 控件级，任意控件底 | 本帧之前的画面 | 本帧有该控件重绘时 |

Mica 是"一张静态图"，Acrylic 是"每帧最多一次的实时计算"。两者的合成配方完全相同，
只是输入源不同：Mica 喂壁纸，Acrylic 喂屏幕内容。

## 2. 配方

两份参考实现（`D:\dev\GitHubClone\d2d-mica`、`microsoft-ui-xaml\controls\dev\Materials\Acrylic`）
用的是同一条链，但**不能照抄**——参考实现把权重塞在 Flood 的 alpha 里，而 Direct2D 的
Blend 效果根本不消费输入 alpha，照抄出来就是一片纯色（见 7.4）。实际这条链是：

```
backdrop（不透明底由绘制前 Clear(fallback) 提供）
  -> GaussianBlur(border = HARD, optimization = SPEED)
  -> Blend LUMINOSITY(上一步, Flood(亮度色))      // 压平明暗
  -> CrossFade(上一步, 输出, luminosityOpacity)   // 按权重回混
  -> CrossFade(上一步, Flood(tint 色), tintOpacity)  // 染色
  -> 绘制时 Noise 平铺 @ 0.02（不烘进图里）
```

四条硬约束：

1. **模糊之前必须垫不透明底**。WinUI 里写得很直白：直接糊带透明的 backdrop 等于跟透明
   混合，模糊基本失效。我们的 scene 是 per-pixel alpha，不做这步会在控件边缘露黑。
2. **先压平明暗，再染色**。第一步用 tint 的亮度把背景的明暗结构拉平（阴影、深色块
   不再透出来），第二步才往 tint 色上染。顺序反了，材质会显得脏。
3. **权重只能用 CrossFade 做，不能塞进 Flood 的 alpha**。Blend 按 100% 混，Flood 给
   0.5 也一样，出来的是一张死图；而且 premultiplied 下还会把 alpha 乘进去越混越暗。
4. **噪声不烘、绘制时铺**。烘进缩略图再拉伸，一颗噪点会被放大成 1.7 颗，糊成一团斑
   （见 7.5）。噪声用 BitmapBrush 的 WRAP 在最终分辨率上 1:1 平铺，0.02 的不透明度，
   再多就脏。

注意 WinUI 源码里 `BlendEffectMode::Luminosity` 和 `Color` 两个枚举名是反的（源码注释
自己写了）。我们直接用 Direct2D 的 `D2D1_BLEND_MODE_LUMINOSITY`，语义是 W3C 标准，
**不需要翻转**。

## 3. 参数

照官方主题资源，不要自己发挥：

| | Tint | TintOpacity | LuminosityOpacity | Blur |
| --- | --- | --- | --- | --- |
| Mica 浅色 | `#F3F3F3` | 0.50 | 1.00 | 见 4.1 |
| Mica 深色 | `#202020` | 0.80 | 1.00 | 见 4.1 |
| Mica Alt 浅色 | `#F3F3F3` | 0.35 | 1.00 | 同 Mica |
| Mica Alt 深色 | `#202020` | 0.65 | 1.00 | 同 Mica |
| Acrylic 浅色 | `#FCFCFC` | 0.00 | 0.85 | sigma 28 |
| Acrylic 深色 | `#2C2C2C` | 0.15 | 0.96 | sigma 28 |

Acrylic 的 tint 权重几乎为零，视觉上几乎全靠 luminosity 那一层——它保留背景的色相，
压掉的是明暗结构。

Blur 的换算：Acrylic 在 1:1 分辨率上烘焙，sigma 直接取 WinUI `BlurRadius` 的一半偏上
（30 的一半是 15，实测 15 太清、能读出背后的字，取 28 才接近 Fluent 的雾感）。
Mica 在 640 宽的缩略图上糊，sigma 9 折算到全窗大约 15。

## 4. 实现

### 4.1 Mica：烘焙一次，尺寸无关

1. `SPI_GETDESKWALLPAPER` 取壁纸路径，WIC 解码；缩放不另起 WIC scaler，直接给
   `BitmapSource` 设 `D2D1_BITMAPSOURCE_PROP_SCALE`，两轴各自算到 640×360。模糊成本
   随之降两个数量级，视觉上没有区别（Mica 本来就看不到细节）。
2. 跑完整条色链（blur + luminosity + crossfade + tint），输出一张**固定尺寸**的位图。
   噪声不烘（那会把颗粒放大 1.7 倍），见 4.3。
3. 绘制时 `DrawImage` 铺满客户区，缩放即可；然后在同一裁剪区上 1:1 叠一遍噪声。

因此**窗口尺寸变化不重烘**，只是拉伸。真正触发重烘的只有：

- 壁纸变了（`WM_SETTINGCHANGE` 且 `wParam == SPI_SETDESKWALLPAPER`）
- 主题变了（tint 和 luminosity 色变）
- 窗口激活态变了（规范要求非激活时退回中性色，不掺壁纸色）

重烘一次 640 长边的整条链在 1ms 以内，用户察觉不到。

**Mica Alt** 与 Mica 只差一个参数：tintOpacity 调低（浅色 0.35 / 深色 0.65），
让壁纸的色更明显，用于带选项卡的窗口。烘焙流程完全共用 `BakeMicaLike`。

**非激活态**：壁纸先过 `D2D1Saturation`（Saturation = 0）再进模糊，得到中性灰底。

### 4.2 Acrylic：每帧一次小快照

1. `Draw` 开头扫命令流，取所有 `Op::Backdrop` 面板的并集，往外扩 3σ（模糊半径）得到
   快照矩形。扩出来的一圈是给模糊取样的，否则边缘会把窗口外的透明拉进来发黑。
2. `snapBmp_->CopyFromBitmap(&dst, scene_, &src)` 把这一块拷进一张普通 D2D 位图。
3. 这张位图直接当模糊输入，烘到与快照同尺寸的 `baked`：先 `Clear(fallback)`，
   再 `DrawImage(色链)`。噪声和这里尺度一致（1:1），所以跟着一起烘，省一次全窗填充。
4. `Op::Backdrop` 执行时按 `matUnion_` 原点取子区，圆角用蒙版层裁。
5. 本帧没有 `Op::Backdrop` 就完全跳过，静止界面零成本。

成本跟面板面积成正比，与窗口大小无关，所以不需要再加降分辨率那一层。
244×76 的 Popover 一次烘焙在 0.2ms 量级。

因为 Mica 已经画进 scene，Acrylic 抓到的 backdrop 天然包含"壁纸色调 + 底下的真实内容"，
面板边缘不会露黑。

脏区重绘时快照是帧首内容，滚动场景下会滞后一帧。因为糊过，肉眼无法分辨。

### 4.3 噪声：只在最终分辨率上铺

噪声是 128×128 的灰噪点纹理，BitmapBrush 的 `EXTEND_MODE_WRAP` 平铺，`noiseOpacity` 0.02。

**不能烘进缩略图**：Mica 的烘焙图是 640×360，铺到 1084×761 的客户区时被放大 1.69 倍，
一颗 1px 的噪点变成 1.7px，再经双线性插值糊开，看起来就是"颗粒过大"。

所以 Mica 的噪声留在 `Renderer::DrawBackdrop` 里：`DrawBitmap` 拉伸完之后，对准同一个
裁剪区 `FillRectangle(noiseBrush)`。平铺步长是 DIP 1:1，不随窗口尺寸变化。这也是
Mica 除 `DrawBitmap` 之外唯一一层逐像素开销。

Acrylic 的烘焙本来就是 1:1（快照 DIP 尺寸 = 烘焙尺寸），噪声跟着烘，省一次面板面积
的额外填充。

## 5. 接口

`include/xgui/Materials/Material.h`：

```
enum class MaterialKind { Solid, Mica, MicaAlt, Acrylic };

struct MaterialSpec {
    MaterialKind kind = MaterialKind::Solid;
    Color tint;              // 叠加色
    float tintOpacity;       // 0.00 ~ 0.80
    Color luminosity;        // 亮度色，通常与 tint 同色
    float luminosityOpacity; // 0.85 ~ 1.00
    float blurSigma;         // 0 = 不糊，只叠色
    float noiseOpacity;      // 0.02
    Color fallback;          // 降级纯色
    float bakeWidth;         // Mica 烘焙长边
};
```

`include/xgui/Renderer.h`：

```
uint32_t AddMaterial(const MaterialSpec&);   // 参数哈希缓存，同 AddShadow
const MaterialSpec* MaterialOf(uint32_t) const;
void SetBackdrop(uint32_t material);         // Mica：窗口基础层
void SetBackdropActive(bool);                // 窗口激活态，非激活去饱和
void InvalidateMaterials();                  // 换主题/换壁纸后重烘
```

`include/xgui/DrawList.h`：

```
// 命令层：只给 Acrylic 用，Mica 是基础层不需要命令
dl.Backdrop(rect, radius, material, opacity);
```

`include/xgui/Popup.h`：

```
popup->SetMaterial(handle);        // 有材质时卡片只留 12% veil
```

预设工厂在各自目录，参数照第 3 节：`MicaSpec(bool dark)`、`MicaFallbackSpec(dark, desktopColor)`、
`MicaAltSpec(bool dark)`、`AcrylicSpec(bool dark)`、`AcrylicPlainSpec(bool dark)`（blurSigma = 0）。
control->SetMaterial("acrylic");        // 主题名
control->SetMaterialHandle(h);          // 直接句柄
```

主题 token 还没接：现在参数写死在 `MicaSpec()` / `AcrylicSpec()` 里，深浅两套工厂都备好了，
等 Theme 支持深色再接 token。

## 6. 性能与降级

- Mica：一张静态图，每帧一次纹理采样；resize 只改 dest。
- Acrylic：单帧一次小区域拷贝 + 一次模糊，成本跟面板面积走；静止时零成本。
- 烘焙失败（效果建不起来、配置非法）：`Op::Backdrop` 退出时用 `spec.fallback` 画纯色，
  位置和圆角不变，控件不会塌。
- 单帧超过 4 个不同 tint 的面板：多出来的直接走纯色，防止有人往列表里塞几十张卡片。
- 降级目前是开关式切换，CrossFade 还没做。

## 7. 实测踩到的坑

1. **D3D 纹理 + `CreateBitmapFromDxgiSurface` 造出来的位图不能喂给效果**。Mica 走
   `BitmapSource`（WIC）没事，Acrylic 把这种位图接到 GaussianBlur 上会以
   「图表中存在配置错误」(0x8899001E) 失败，画面全空。改用 `CopyFromBitmap` 拷到一张
   普通 D2D 位图。
2. **`D2D1_BITMAP_OPTIONS_CANNOT_DRAW` 在本机 `CreateBitmap` 直接失败**，快照位图得用
   `D2D1_BITMAP_OPTIONS_NONE`。
3. **别用 Flood + Composite 垫不透明底**。Flood 的输出范围是无限大，Composite 的输出
   跟着变无限，模糊同样报 0x8899001E。改成烘焙时先 `Clear(fallback)`。
4. **`DrawImage(img, point, rect, mode)` 的 rect 是"源区域"，不是目标框**。拿它铺满客户区
   只会得到一片 1:1 的小图（第一版 Mica 就栽在这）；铺满要用
   `DrawBitmap(dest, opacity, mode, src)`。
5. **材质句柄要在建页面之前注册**。`AddMaterial` 写在 `Build()` 末尾时，同一个 `Build()`
   里创建的浮层拿到的还是 `kNoMaterial`，浮层会安静地走纯色分支。
6. 带 alpha 的画面直接糊会跟透明混合，边缘发黑；所以快照范围要往外扩 3σ。
7. 噪声图别缩放，用 WRAP 平铺；缩放会让颗粒变成块。
8. 壁纸可能是纯色（没有文件），此时直接用 `GetSysColor(COLOR_DESKTOP)` 当前景色。
9. **Blend 效果不吃输入的 alpha**。参考实现把 `tintOpacity` / `luminosityOpacity` 塞在
   Flood 的 alpha 里，在 Direct2D 上完全无效——它按 100% 混，材质退化成纯色，"开材质"和
   "关材质"几乎没区别（Acrylic 就被当成"没效果"）。权重必须落在 CrossFade 上：
   `out = lerp(输入, blend 结果, opacity)`。而且 Flood 必须给 alpha = 1，否则
   premultiplied 下 alpha 被一起乘掉，整张图越混越暗。
10. **`D2D1_BLEND_MODE_COLOR` 在 premultiplied 输入上会把图压暗**（实测整窗塌成深灰蓝）。
   染色别用 COLOR 混合，直接 CrossFade 向 tint 色淡入，权重是真正的线性插值，视觉上无差。
11. **噪声不能在缩略图上烘**。640×360 的烘焙图被拉伸到 1084×761，一颗噪声变成 1.7 颗，
    再经线性插值糊成斑——这就是"Mica 噪点过大"的原因。噪声挪到 `DrawBackdrop`，在最终
    分辨率上 1:1 平铺（这也是 DrawImage 拉伸之外唯一一层逐像素开销）。Acrylic 的烘焙本来
    就是 1:1，噪声留在烘焙里即可。

## 8. 实现现状

已完成（提交 `1acb4f9`、`e18e3d9`、`0ac91c7`、`ef8335f`，以及本轮修复）：

- `MaterialSpec` / `AddMaterial` / `MaterialOf` / `SetBackdrop` / `SetBackdropActive` /
  `InvalidateMaterials`，句柄按参数哈希缓存
- Mica、MicaAlt、Acrylic 三条烘焙链，共用一个 `MaterialEntry`（每个材质一套效果实例）
- `Op::Backdrop` + 圆角蒙版 + 降级纯色 + 4 个面板预算
- Popover 挂 Acrylic；画廊整窗 Mica；`WM_ACTIVATE` 接激活态去饱和
- 深色主题（`ApplyFluent2Dark`）+ 设置页（深浅色 / 窗口底三档 / Acrylic 开关）
- 权重走 CrossFade（`tintOpacity` / `luminosityOpacity` 真正生效）
- 噪声改绘制期 1:1 平铺，颗粒不再被放大

待办：

- MicaAlt 没有演示位，要等第 5 页的选项卡场景
- CrossFade 不支持时的降级没做（D2D 1.0 设备上会整条链失败，目前只落盘日志）
- Acrylic 的 baked 尺寸按 DIP 算，125% / 150% 缩放下噪声粒度会被放大，需要按像素算

## 9. 参考

- `D:\dev\GitHubClone\d2d-mica` —— 纯 Direct2D 的 Mica，effect 链和壁纸处理照它
- `D:\dev\GitHubClone\microsoft-ui-xaml\controls\dev\Materials\Acrylic` —— 官方配方、
  参数默认值、CrossFade 降级
- `D:\studu\Microsoft_Fluent2_Design_System.txt` —— 四种材质的定义与使用场景
