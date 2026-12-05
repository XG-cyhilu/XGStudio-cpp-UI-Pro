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
用的是同一条链：

```
backdrop（先 SOURCE_OVER 合成到不透明 fallback 上）
  -> GaussianBlur(border = HARD, optimization = SPEED)
  -> Blend LUMINOSITY(上一步, Flood(亮度色 @ luminosityOpacity))
  -> Blend COLOR(上一步, Flood(tint 色 @ tintOpacity))
  -> Composite SOURCE_OVER(上一步, Noise 平铺 @ 0.02)
```

三条硬约束：

1. **模糊之前必须垫不透明底**。WinUI 里写得很直白：直接糊带透明的 backdrop 等于跟透明
   混合，模糊基本失效。我们的 scene 是 per-pixel alpha，不做这步会在控件边缘露黑。
2. **先 LUMINOSITY 再 COLOR**。第一步用 tint 的亮度把背景的明暗结构压平（阴影、深色块
   不再透出来），第二步才把 tint 的色相染回去。顺序反了，材质会显得脏。
3. **噪声用 Border 的 WRAP 无限平铺**，不要拉伸。0.02 的不透明度，再多就脏。

注意 WinUI 源码里 `BlendEffectMode::Luminosity` 和 `Color` 两个枚举名是反的（源码注释
自己写了）。我们直接用 Direct2D 的 `D2D1_BLEND_MODE_LUMINOSITY` / `D2D1_BLEND_MODE_COLOR`，
语义是 W3C 标准，**不需要翻转**，`d2d-mica` 的用法是对的。

## 3. 参数

照官方主题资源，不要自己发挥：

| | Tint | TintOpacity | LuminosityOpacity | Blur |
| --- | --- | --- | --- | --- |
| Mica 浅色 | `#F3F3F3` | 0.50 | 1.00 | 见 4.1 |
| Mica 深色 | `#202020` | 0.80 | 1.00 | 见 4.1 |
| Acrylic 浅色 | `#FCFCFC` | 0.00 | 0.85 | sigma 15 |
| Acrylic 深色 | `#2C2C2C` | 0.15 | 0.96 | sigma 15 |

Acrylic 的 tint 权重几乎为零，视觉上几乎全靠 luminosity 那一层——它保留壁纸的色相，
压掉的是明暗结构。

Blur 的换算：WinUI Composition 的 `BlurAmount` 是 DIP 半径（30），Direct2D 的
`D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION` 是 sigma，取半径的一半，即 15。
`d2d-mica` 里写的 80 是壁纸像素尺度，不能直接搬到 DIP 空间。

## 4. 实现

### 4.1 Mica：烘焙一次，尺寸无关

1. `SPI_GETDESKWALLPAPER` 取壁纸路径 —— 解码时先缩到长边 640（WIC scaler），
   模糊成本随之降两个数量级，视觉上没有区别（Mica 本来就看不细节）。
2. 跑完整条链（blur + luminosity + color + noise），输出一张**固定尺寸**的位图。
3. 绘制时 `DrawImage` 铺满客户区，缩放即可。

因此**窗口尺寸变化不重烘**，只是拉伸。真正触发重烘的只有：

- 壁纸变了（`WM_SETTINGCHANGE` 且 `wParam == SPI_SETDESKWALLPAPER`）
- 主题变了（tint 和 luminosity 色变）
- 窗口激活态变了（规范要求非激活时退回中性色，不掺壁纸色）

重烘一次 640 长边的整条链在 1ms 以内，用户察觉不到。

**Mica Alt** 与 Mica 只差一个参数：tintOpacity 调低（浅色 0.35 / 深色 0.65），
让壁纸的色更明显，用于带选项卡的窗口。

**非激活态**：壁纸缩略图先过一遍饱和度 0 的 ColorMatrix，再走同一条链，得到中性灰底。

### 4.2 Acrylic：帧首一次快照

1. `Draw` 开头，若本帧命令流里存在 `Op::Backdrop`，从 `sceneTex_` 用
   `CopySubresourceRegion` 拷一份到快照纹理（全窗一次，固定成本）。
2. 快照先 SOURCE_OVER 到不透明 fallback，再 `Scale 0.5 -> GaussianBlur -> 原尺寸`，
   成本约降到四分之一。
3. `Op::Backdrop` 执行时按控件矩形 `DrawImage` 取子区域，叠 tint 那几步已经在烘焙好的
   effect 里，不需要每处重跑。
4. 本帧没有 `Op::Backdrop` 就完全跳过，静止界面零成本。

因为 Mica 已经画进 scene，Acrylic 抓到的 backdrop 天然包含"壁纸色调 + 底下的真实内容"，
面板边缘不会露黑。

脏区重绘时快照是帧首内容，滚动场景下会滞后一帧。因为糊过，肉眼无法分辨。

## 5. 接口

```
struct MaterialSpec {
    Color tint;              // 叠加色
    float tintOpacity;       // 0.00 ~ 0.80
    Color luminosity;        // 亮度色，通常与 tint 同色
    float luminosityOpacity; // 0.85 ~ 1.00
    float blurSigma;         // 0 = 不糊，只叠色
    float noiseOpacity;      // 0.02
    Color fallback;          // 降级纯色
    bool  alt;               // Mica Alt
};

uint32_t Renderer::AddMaterial(const MaterialSpec&);   // 参数哈希缓存，同 AddShadow
void     Renderer::SetBackdrop(uint32_t material);     // Mica：窗口基础层
```

```
// 命令层：只给 Acrylic 用，Mica 是基础层不需要命令
dl.Backdrop(rect, radius, materialHandle, opacity);

// 控件层：任何控件一行挂上
control->SetMaterial("acrylic");        // 主题名
control->SetMaterialHandle(h);          // 直接句柄
```

主题 token：

```
material.mica.tint=#F3F3F3
material.mica.tintOpacity=0.50
material.mica.luminosityOpacity=1.00
material.acrylic.tint=#FCFCFC
material.acrylic.tintOpacity=0.00
material.acrylic.luminosityOpacity=0.85
material.acrylic.blur=15
material.noise=0.02
```

深浅两套都要写，`AddMaterial` 在主题切换时重建句柄。

## 6. 性能与降级

- Mica：一张静态图，每帧最多一次纹理采样；resize 只是 dest 变。
- Acrylic：单帧一次拷贝 + 一次模糊，与材质控件数量无关；静止时零成本。
- 模糊失败（effect 创建不出、设备能力不足）：`AddMaterial` 返回只含 fallback 的规格，
  界面变成纯色，但位置和圆角不变。
- 单帧材质块超过 8 个：多出来的降级成纯色，防止有人往列表里塞几十张卡片。
- 降级时用 CrossFade 把权重从 1 滑到 0，不要开关式切换。

## 7. 坑

1. 不能对 scene 自己 `CopyFromBitmap`（同资源读写），必须走 D3D 层的
   `CopySubresourceRegion`，且不能在 `BeginDraw` 中间插。
2. 带 alpha 的画面直接糊会跟透明混合，边缘发黑；先垫不透明 fallback。
3. 材质套材质会互相喂模糊结果，限制同一时刻只有一层，内层要材质直接降级纯色。
4. 噪声图别缩放，用 WRAP 平铺；缩放会让颗粒变成块。
5. 壁纸可能是纯色（没有文件），此时直接用 `GetSysColor(COLOR_DESKTOP)` 当前景色。

## 8. 落地顺序

1. `MaterialSpec` + `AddMaterial` + token（先只有纯色分支，跑通接口）
2. Mica 烘焙 + `SetBackdrop`，画廊整窗换成 Mica，截图核对浅色/深色/非激活
3. Acrylic 快照管线和 `Op::Backdrop`，先挂 Popover / Dialog
4. 再放开到任意控件，补 CrossFade 降级和数量上限

## 9. 参考

- `D:\dev\GitHubClone\d2d-mica` —— 纯 Direct2D 的 Mica，effect 链和壁纸处理照它
- `D:\dev\GitHubClone\microsoft-ui-xaml\controls\dev\Materials\Acrylic` —— 官方配方、
  参数默认值、CrossFade 降级
- `D:\studu\Microsoft_Fluent2_Design_System.txt` —— 四种材质的定义与使用场景
