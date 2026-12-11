// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 着色器源码。运行时 D3DCompile，方便调试时改一行就重跑，不用等离线编译。

#pragma once

namespace xgui {

// 主绘制：一个实例出 4 个顶点，像素着色器按 kind 分支解析求距离场。
inline const char* kMainHlsl = R"HLSL(
struct Inst {
    float4 rect;
    float4 prm;
    float4 col;
    float4 uv;
    float4 m0;
    float4 m1;
    float4 clip;
    float4 extra;
    float4 mat;
    float4 tint;
};

cbuffer Globals : register(b0) {
    float2 gViewport;   // 物理像素
    float  gScale;      // dpi / 96
    float  gPad;
};

StructuredBuffer<Inst> gInst : register(t0);
Texture2D<float>  atlasTex : register(t1);
Texture2D<float4> imgAtlas : register(t2);
Texture2D<float4> matTex   : register(t3);
Texture2D<float4> acrTex   : register(t4);

SamplerState sampPoint  : register(s0);
SamplerState sampLinear : register(s1);

struct VSOut {
    float4 pos    : SV_Position;
    float2 local  : TEXCOORD0;   // 内容坐标（DIP）
    float2 screen : TEXCOORD2;   // 屏幕坐标（DIP），裁剪用
    nointerpolation uint iid : TEXCOORD1;
};

// 4 个顶点铺成一条三角形条带：0=(0,0) 1=(1,0) 2=(0,1) 3=(1,1)
VSOut VSMain(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    VSOut o;
    // 诊断：gPad 置 1 时忽略实例与常量，直接铺满屏幕
    if (gPad > 0.5) {
        Inst di = gInst[iid];
        float2 c0 = float2(vid & 1, (vid >> 1) & 1);
        o.pos = float4(c0.x * 2.0 - 1.0, 1.0 - c0.y * 2.0, 0.0, 1.0);
        o.local = di.rect.zw;   // 期望收到 (1084, 792)
        o.screen = 0.0;
        o.iid = 0;
        return o;
    }

    Inst it = gInst[iid];
    float2 c = float2(vid & 1, (vid >> 1) & 1);

    uint kind = (uint)it.prm.w;
    // 外扩：描边半宽 + 一像素抗锯齿余量；阴影要再放出一圈模糊半径，
    // 圆和圆弧的 rect 宽高是 0，外扩必须带上半径本身，否则 quad 只有 2×2
    float pad = it.prm.y + 1.0;
    if (kind == 7) pad = it.prm.y + it.extra.y * 2.0 + 1.0;
    if (kind == 2 || kind == 6) pad += it.prm.x;
    // 字形 quad 必须严格等于图集里那块字形的像素矩形。UV 是整幅 0..1 直接铺满
    // quad 的，外扩多少就等于把覆盖率图整体拉伸多少：point 采样下会隔行重复、
    // 跳过别的行，边缘的灰阶被啃掉，观感就是"这个字根本没抗锯齿"。
    if (kind == 3) pad = 0.0;
    if (kind == 4 || kind == 8 || kind == 9) pad = 1.0;

    float2 lo = it.rect.xy - pad;
    float2 hi = it.rect.xy + it.rect.zw + pad;
    float2 lp = lerp(lo, hi, c);

    // 内容坐标 -> 屏幕 DIP -> 物理像素
    float2 sp = float2(it.m0.x * lp.x + it.m0.y * lp.y + it.m0.z,
                       it.m1.x * lp.x + it.m1.y * lp.y + it.m1.z);
    float2 px = sp * gScale;

    o.pos = float4(px.x / gViewport.x * 2.0 - 1.0,
                   1.0 - px.y / gViewport.y * 2.0, 0.0, 1.0);
    o.local = lp;
    o.screen = sp;
    o.iid = iid;
    return o;
}

// 圆角矩形的有符号距离：负在里面。p 相对中心，b 是半宽高。
float sdRoundBox(float2 p, float2 b, float r) {
    float2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

float hash21(float2 p) {
    return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453);
}

float4 PSMain(VSOut i) : SV_Target {
    // 诊断第三步：直接把实例颜色铺上去，验证 col 字段的偏移
    if (gPad > 2.5) {
        Inst di = gInst[i.iid];
        return float4(di.col.rgb, 1.0);
    }
    // 诊断第二步：位置仍由实例算，颜色写死，验证 VS 的实例读取
    if (gPad > 1.5) return float4(1.0, 0.0, 1.0, 1.0);

    // 诊断：gPad 置 1 时整屏涂洋红，用来区分"管线没通"和"实例数据不对"
    if (gPad > 0.5) {
        return float4(saturate(i.local.x / 1084.0), saturate(i.local.y / 792.0), 0.5, 1.0);
    }

    Inst it = gInst[i.iid];
    uint kind = (uint)it.prm.w;

    float2 half = it.rect.zw * 0.5;
    float2 ctr  = it.rect.xy + half;
    float2 p    = i.local;
    float2 pxs  = p * gScale;

    // 抗锯齿尺度：内容单位 -> 物理像素。带缩放时不能用全局 gScale，
    // 否则缩小一半的控件边缘会糊成两像素、放大一半的会硬得像台阶。
    float aa = max(it.extra.z, 1e-3);

    // 裁剪在屏幕 DIP 空间判断：裁剪框是控件给的屏幕矩形，
    // 不受内容变换影响，滚动容器和圆角卡片都不会因为平移而跑偏。
    if (it.clip.z > 0.0) {
        float2 s = i.screen;
        if (it.extra.x > 0.0) {
            float2 ch = it.clip.zw * 0.5;
            float2 q = abs(s - (it.clip.xy + ch)) - ch + it.extra.x;
            float dc = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - it.extra.x;
            if (dc > 0.0) discard;
        } else if (s.x < it.clip.x || s.y < it.clip.y ||
                   s.x > it.clip.x + it.clip.z || s.y > it.clip.y + it.clip.w) {
            discard;
        }
    }

    float4 outc = float4(0.0, 0.0, 0.0, 0.0);

    if (kind == 0 || kind == 1) {
        float r = min(it.prm.x, min(half.x, half.y));
        float d = sdRoundBox(p - ctr, half, r);
        if (kind == 1) d = abs(d) - it.prm.y;
        float cov = saturate(0.5 - d * aa);
        outc = it.col * cov;
    }
    else if (kind == 2) {
        float d = length(p - it.rect.xy) - it.prm.x;
        outc = it.col * saturate(0.5 - d * aa);
    }
    else if (kind == 3) {
        float2 t = (p - it.rect.xy) / max(it.rect.zw, 1e-4);
        float a = atlasTex.SampleLevel(sampPoint, lerp(it.uv.xy, it.uv.zw, t), 0);
        outc = it.col * a;
    }
    else if (kind == 4) {
        float2 t = (p - it.rect.xy) / max(it.rect.zw, 1e-4);
        float4 s = imgAtlas.SampleLevel(sampLinear, lerp(it.uv.xy, it.uv.zw, t), 0);
        s.rgb *= s.a;   // 图集存非预乘，合成前转预乘
        float r = min(it.prm.x, min(half.x, half.y));
        float d = sdRoundBox(p - ctr, half, r);
        outc = s * saturate(0.5 - d * aa);
    }
    else if (kind == 5) {
        float2 a = it.uv.zw, b = it.uv.xy;
        float2 pa = p - a, ba = b - a;
        float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-6));
        float d = length(pa - ba * h) - it.prm.y;
        outc = it.col * saturate(0.5 - d * aa);
    }
    else if (kind == 6) {
        float2 v = p - it.rect.xy;
        float rad = it.prm.x;
        float d = abs(length(v) - rad) - it.prm.y;
        float from = it.uv.x, sweep = it.uv.y;
        if (sweep < 359.0) {
            float ang = degrees(atan2(v.y, v.x));
            if (ang < 0.0) ang += 360.0;
            float f = fmod(from, 360.0);
            if (f < 0.0) f += 360.0;
            float rel = ang - f;
            if (rel < 0.0) rel += 360.0;
            if (rel > sweep) {
                float a0 = radians(from), a1 = radians(from + sweep);
                float d0 = length(v - rad * float2(cos(a0), sin(a0))) - it.prm.y;
                float d1 = length(v - rad * float2(cos(a1), sin(a1))) - it.prm.y;
                d = min(d0, d1);
            }
        }
        outc = it.col * saturate(0.5 - d * aa);
    }
    else if (kind == 7) {
        float r = min(it.prm.x, min(half.x, half.y));
        float d = sdRoundBox(p - ctr, half, r);
        float sigma = max(it.extra.y, 0.5);
        // smoothstep 两端各让 2 sigma，形状边界上正好落到 0.5，
        // 和高斯 CDF 在零点取值一致，尾部也够软
        float cov = 1.0 - smoothstep(-2.0 * sigma, 2.0 * sigma, d);
        outc = it.col * cov;
    }
    else if (kind == 8 || kind == 9) {
        float2 t = (p - it.rect.xy) / max(it.rect.zw, 1e-4);
        float2 uv = lerp(it.uv.xy, it.uv.zw, t);
        float4 s = (kind == 9) ? acrTex.SampleLevel(sampLinear, uv, 0)
                               : matTex.SampleLevel(sampLinear, uv, 0);
        float a = saturate(s.a);
        // 材质纹理存的是预乘位图，先反预乘再做颜色处理，最后再乘回去
        float3 base = s.rgb / max(a, 1e-4);
        // 去饱和：Win11 的 Mica 几乎看不出壁纸色相，只留明暗块（extra.w = saturation）
        float lum = dot(base, float3(0.2126, 0.7152, 0.0722));
        base = lerp(lum.xxx, base, saturate(it.extra.w));
        // 亮度归一：out = in * lumScale + lumOffset，把壁纸推到主题色的量级
        base = base * it.mat.x + it.mat.y;
        // 往 tint 淡入（tintOpacity = 0 全壁纸，1 纯 tint）
        base = lerp(base, it.tint.rgb, it.mat.z);
        s = float4(base * a, a);
        if (it.mat.w > 0.0) {
            float n = hash21(pxs) - 0.5;
            s.rgb += n * it.mat.w * a;
        }
        float r = min(it.prm.x, min(half.x, half.y));
        float d = sdRoundBox(p - ctr, half, r);
        outc = s * saturate(0.5 - d * aa);
    }

    outc *= it.prm.z;   // 逐实例不透明度
    return outc;
}
)HLSL";

// 全屏 pass：降采样 + 可分离高斯。模糊用，材质烘焙也用。
inline const char* kPostHlsl = R"HLSL(
cbuffer Post : register(b0) {
    float2 gTexel;    // 1/宽, 1/高（目标）
    float2 gDir;      // 模糊方向
    float  gSigma;    // 像素
    float  gMode;     // 0 = 盒式降采样，1 = 高斯
    float2 gPad;
};

Texture2D srcTex : register(t0);
SamplerState samp : register(s0);

struct FSOut {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

FSOut VSFull(uint vid : SV_VertexID) {
    float2 c = float2(vid & 1, (vid >> 1) & 1);
    FSOut o;
    o.pos = float4(c.x * 2.0 - 1.0, 1.0 - c.y * 2.0, 0.0, 1.0);
    o.uv = c;
    return o;
}

float4 PSFull(FSOut i) : SV_Target {
    // mode 2：一次双线性采样，用来把任意尺寸的源拉伸到目标
    if (gMode > 1.5) {
        return srcTex.SampleLevel(samp, i.uv, 0);
    }
    if (gMode < 0.5) {
        // 4x4 平均，一次落到位
        float4 acc = 0.0;
        [unroll]
        for (int y = 0; y < 4; ++y) {
            [unroll]
            for (int x = 0; x < 4; ++x) {
                float2 o = (float2(x, y) + 0.5) / 4.0 - 0.5;
                acc += srcTex.SampleLevel(samp, i.uv + o * gTexel * 4.0, 0);
            }
        }
        return acc / 16.0;
    }

    // 13 tap 高斯，步长 sigma/2，覆盖正负 3 sigma
    float4 acc = 0.0;
    float wsum = 0.0;
    [unroll]
    for (int k = -6; k <= 6; ++k) {
        float x = (float)k * 0.5;
        float w = exp(-0.5 * x * x);
        acc += srcTex.SampleLevel(samp, i.uv + gDir * gTexel * k * (gSigma * 0.5), 0) * w;
        wsum += w;
    }
    return acc / wsum;
}
)HLSL";

} // namespace xgui
