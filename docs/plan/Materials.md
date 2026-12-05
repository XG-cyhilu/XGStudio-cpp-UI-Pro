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

参考实现（`D:\dev\GitHubClone\d2d-mica`、`microsoft-ui-xaml\controls\dev\Materials\Acrylic`）
的链路是 blur → Blend LUMINOSITY → Blend COLOR → Composite(noise)，但**直接照抄做不出
Mica 的观感**，踩了三个坑（详见第 7 节）：

- Blend 系效果不吃输入 alpha，把权重塞进 Flood 的 `TintOpacity` / `TintLuminosityOpacity`
  等于没写，出来是一片纯色；
- LUMINOSITY 在深色高饱和壁纸上是"先 SetLum 再 clip"，结果是发光的脏色块；
- COLOR 在 premultiplied 上会把 alpha 一起乘掉，越混越暗。

所以这条链改成只用 CrossFade 的纯线性插值：

```
backdrop（不透明底由绘制前 Clear(fallback) 提供）
  -> GaussianBlur(border = HARD, optimization = SPEED)
  -> CrossFade(Flood(tint 色), 上一步, weight = tintOpacity)   // 压平 + 染色
  -> 绘制时 Noise 平铺 @ 0.02（Mica）、烘焙时叠（Acrylic，1:1）
```

三条硬约束：

1. **模糊之前必须垫不透明底**。WinUI 里写得很直白：直接糊带透明的 backdrop 等于跟透明
   混合，模糊基本失效。我们的 scene 是 per-pixel alpha，不做这步会在控件边缘露黑。
2. **权重只能用 CrossFade 做**，且 `D2D1_CROSSFADE_PROP_WEIGHT` 实测是**第一个输入**
   的权重（与 MSDN 描述相反）：0 = 全取输入 0，1 = 全取输入 1。输入 0 放 tint、
   权重直接给 `tintOpacity`，"往 tint 色淡入多少"就是一个数，语义不会绕。
3. **噪声不烘、绘制时铺**。烘进缩略图再拉伸，一颗噪点会被放大成 1.7 颗，糊成一团斑
   （见 7.5）。噪声用 BitmapBrush 的 WRAP 在最终分辨率上 1:1 平铺，0.02 的不透明度，
   再多就脏。

"按比例往 tint 色淡入"这一个动作同时干了两件事：把壁纸的明暗压平（对比度乘 1-tintOpacity），
也把壁纸的色度按同一比例收掉。这正是 Fluent 的 Mica 底色看上去"只剩一层色晕"的原因。

## 3. 参数

Tint 色照官方主题资源，权重必须调高（原因见下）：

| | Tint | TintOpacity | Blur |
| --- | --- | --- | --- |
| Mica 浅色 | `#F3F3F3` | 0.85（官方 0.50） | 宽度 / 24 |
| Mica 深色 | `#202020` | 0.88（官方 0.80） | 宽度 / 24 |
| Mica Alt 浅色 | `#F3F3F3` | 0.75 | 宽度 / 24 |
| Mica Alt 深色 | `#202020` | 0.82 | 宽度 / 24 |
| Acrylic 浅色 | `#FCFCFC` | 0.55 | sigma 28 |
| Acrylic 深色 | `#2C2C2C` | 0.72 | sigma 28 |

**为什么官方 0.50 在我们要写 0.85**：Win11 的 Mica 底色不是"糊出来的壁纸"，是 DWM
给的一份已经匀化、已经压过对比的低频色。我们直接糊原图，只留 0.5 的话，壁纸的亮斑、
暗角和色块都会整块留在窗口底上——看起来就是"一张模糊的壁纸"，而不是 Mica。0.85 之后
壁纸只剩一层极淡的色晕，和系统里的观感对得上。

Acrylic 同理：官方的 0.0 / 0.85 是"亮度替换 85%"，这条链里换成 0.55 的白色淡入，
玻璃比周围内容亮一点点，压在白卡片上不发脏。

Blur 的换算：**sigma 必须按宽度比例算，不能抄像素值**。参考实现在 1920 宽的壁纸原图上
用 sigma 80，即宽度 / 24；我们的烘焙图是 640 宽，等效值就是 27。之前写 9（宽度 / 71）
糊得太轻，是"Mica 不像 Mica"的直接原因。

Acrylic 在 1:1 分辨率上烘焙，sigma 取 WinUI `BlurRadius` 的一半偏上（30 的一半是 15，
实测 15 太清、能读出背后的字，取 28 才接近 Fluent 的雾感）。

## 4. 实现

### 4.1 Mica：烘焙一次，尺寸无关

1. `SPI_GETDESKWALLPAPER` 取壁纸路径，WIC 解码；缩放不另起 WIC scaler，直接给
   `BitmapSource` 设 `D2D1_BITMAPSOURCE_PROP_SCALE`，两轴各自算到 640×360。模糊成本
   随之降两个数量级，视觉上没有区别（Mica 本来就看不到细节）。
2. 跑完整条色链（blur + crossfade tint），输出一张**固定尺寸**的位图。
   噪声不烘（那会把颗粒放大 1.7 倍），见 4.3。
3. 绘制时 `DrawImage` 铺满客户区，缩放即可；然后在同一裁剪区上 1:1 叠一遍噪声。

因此**窗口尺寸变化不重烘**，只是拉伸。真正触发重烘的只有：

- 壁纸变了（`WM_SETTINGCHANGE` 且 `wParam == SPI_SETDESKWALLPAPER`）
- 主题变了（tint 色变）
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
   "关材质"几乎没区别（Acrylic 就被当成"没效果"）。权重必须落在 CrossFade 上。
10. **`D2D1_BLEND_MODE_COLOR` 在 premultiplied 输入上会把图压暗**（实测整窗塌成深灰蓝），
    染色别用 COLOR 混合。
11. **LUMINOSITY 在深色高饱和壁纸上会"发光"**。它是 SetLum 之后 clip：星空那种暗而饱和的
    蓝色被强行拉到 0.95 亮度，色度保留不住，clip 出一块块脏色。这条也正是"不像 Mica"的
    一半原因，最后整条 Blend 都拿掉了。
12. **`D2D1_CROSSFADE_PROP_WEIGHT` 是第一个输入的权重**，与 MSDN 的说法相反。
    按文档把 tint 放第二个输入、权重给 0.85，得到的是一整窗壁纸（实测踩过）。
13. **sigma 必须按宽度比例算**。参考实现是"1920 宽 / sigma 80"，照抄 9 到 640 宽的烘焙图
    上等于只糊了 1/7，壁纸轮廓全在。
14. **噪声不能在缩略图上烘**。640×360 的烘焙图被拉伸到 1084×761，一颗噪声变成 1.7 颗，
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
- 整条链收敛到 blur + CrossFade tint（去掉 Blend LUMINOSITY / COLOR）
- tintOpacity 按"从原图浮出来的观感"重定（Mica 0.85 / 0.88），sigma 按宽度 / 24 换算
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
