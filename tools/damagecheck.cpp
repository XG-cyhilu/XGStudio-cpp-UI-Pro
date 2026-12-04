// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 增量重绘自检：逐帧对比"只画脏区"与"整帧重画"，要求逐像素一致。
// 这是脏区 + layer 架构的正确性底线——不一致就说明有内容没被重画或被多画了一次。

#include "xgui/Control.h"
#include "xgui/Renderer.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace xgui;

namespace {

struct Card {
    Rect rect;
    float level = 0.f;
    float target = 0.f;
    uint32_t title = 0;
    uint32_t body = 0;
};

struct Scene {
    Renderer r;
    DrawList dl;
    Theme theme;
    std::vector<Card> cards;
    uint32_t shadow[3] = {};
    Color bg, surface, text, textSecondary, accent, border;
    float radius = 6.f;
    float radiusButton = 2.f;
} s;

float ShadowPadMax() { return s.r.ShadowPad(s.shadow[2]) + 8.f; }
Rect DamageOf(const Card& c) { return c.rect.Inflate(ShadowPadMax()); }

void PaintCard(const Card& c) {
    Rect rc = c.rect;
    rc.y -= c.level * 6.f;
    uint32_t sid = s.shadow[c.level <= 0.5f ? 0 : (c.level <= 1.5f ? 1 : 2)];
    s.dl.Shadow(rc, s.radius, sid);
    s.dl.FillRound(rc, s.radius, s.surface);
    s.dl.Text(c.title, Rect(rc.x + 16.f, rc.y + 16.f, rc.w - 32.f, 22.f), s.text);
    s.dl.Text(c.body, Rect(rc.x + 16.f, rc.y + 44.f, rc.w - 32.f, 60.f), s.textSecondary);
    s.dl.Line(Point(rc.x + 16.f, rc.y + 120.5f), Point(rc.R() - 16.f, rc.y + 120.5f), 1.f,
              s.border);
    s.dl.FillRound(Rect(rc.x + 16.f, rc.y + 134.f, 72.f, 26.f), s.radiusButton, s.accent);
}

void Paint(const Rect& dirty) {
    s.dl.Reset();
    s.dl.FillRect(s.r.ClientRect(), s.bg);
    for (const Card& c : s.cards) {
        if (!c.rect.Intersects(dirty)) continue;
        PaintCard(c);
    }
    s.r.Draw(s.dl, dirty);
}

struct DiffResult {
    size_t pixels = 0;
    int l = 1 << 30, t = 1 << 30, r = -1, b = -1;
};

DiffResult Compare(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int w, int h) {
    DiffResult d;
    if (a.size() != b.size()) { d.pixels = (size_t)-1; return d; }
    for (int y = 0; y < h; ++y) {
        const uint8_t* pa = a.data() + (size_t)y * w * 4;
        const uint8_t* pb = b.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x) {
            if (pa[x * 4] != pb[x * 4] || pa[x * 4 + 1] != pb[x * 4 + 1] ||
                pa[x * 4 + 2] != pb[x * 4 + 2] || pa[x * 4 + 3] != pb[x * 4 + 3]) {
                ++d.pixels;
                d.l = (std::min)(d.l, x);
                d.r = (std::max)(d.r, x);
                d.t = (std::min)(d.t, y);
                d.b = (std::max)(d.b, y);
            }
        }
    }
    return d;
}

} // namespace

int main(int argc, char** argv) {
    const float dpi = argc > 1 ? (float)atof(argv[1]) : 96.f;
    const float kScale = dpi / 96.f;
    const int W = (int)(1084 * kScale), H = (int)(760 * kScale);
    if (!s.r.InitOffscreen(W, H, dpi)) {
        std::printf("FAIL  init offscreen\n");
        return 1;
    }

    ApplyFluent2(s.theme);
    s.bg = s.theme.ColorOf("surface.base", Color::Hex(0xFFF5F5F7));
    s.surface = s.theme.ColorOf("surface.card", Color::White());
    s.text = s.theme.ColorOf("text.primary", Color::Hex(0xFF1B1B1B));
    s.textSecondary = s.theme.ColorOf("text.secondary", Color::Hex(0xFF5C5C5C));
    s.accent = s.theme.ColorOf("accent.base", Color::Hex(0xFF0F6CBD));
    s.border = s.theme.ColorOf("stroke.subtle", Color::Hex(0xFFE0E0E0));
    s.radius = s.theme.Number("card.radius", 6.f);
    s.radiusButton = s.theme.Number("button.radius", 2.f);

    const Color shadowColor = s.theme.ColorOf("shadow.color", Color::Hex(0x1A000000));
    auto mk = [&](const char* tier, float ds, float dd) {
        ShadowSpec spec;
        spec.count = 1;
        spec.layers[0].sigma = s.theme.Number(std::string("shadow.") + tier + ".sigma", ds);
        spec.layers[0].dx = 0.f;
        spec.layers[0].dy = s.theme.Number(std::string("shadow.") + tier + ".dy", dd);
        spec.layers[0].color = shadowColor;
        return spec;
    };
    s.shadow[0] = s.r.AddShadow(mk("rest", 2.f, 1.f));
    s.shadow[1] = s.r.AddShadow(mk("hover", 12.f, 4.f));
    s.shadow[2] = s.r.AddShadow(mk("overlay", 22.f, 8.f));

    TextSpec ts; ts.size = 15.f; ts.weight = 600;
    TextSpec bs; bs.size = 13.f;
    const Rect client = s.r.ClientRect();
    const float margin = 24.f, gap = 16.f, ch = 172.f;
    const float cw = (client.w - margin * 2.f - gap * 2.f) / 3.f;
    for (int i = 0; i < 12; ++i) {
        Card c;
        c.rect = Rect(margin + (i % 3) * (cw + gap), 72.f + (i / 3) * (ch + gap), cw, ch);
        c.title = s.r.AddText(L"卡片 " + std::to_wstring(i + 1), ts, cw - 32.f);
        c.body = s.r.AddText(L"脏区必须覆盖阴影外扩。", bs, cw - 32.f);
        s.cards.push_back(c);
    }

    Paint(s.r.ClientRect());

    const int kFrames = 40;
    int badFrames = 0;
    size_t worst = 0;
    std::vector<uint8_t> inc, ref;
    int iw = 0, ih = 0;

    for (int f = 0; f < kFrames; ++f) {
        // 第 0 帧悬停卡 1，第 20 帧切到卡 4（跨行，脏区会变成大包围盒）
        if (f == 0 || f == 20) {
            for (Card& c : s.cards) c.target = 0.f;
            s.cards[f == 0 ? 1 : 5].target = 1.f;
        }

        Rect damage;
        bool moved = false;
        for (Card& c : s.cards) {
            float diff = c.target - c.level;
            if (std::abs(diff) < 1e-3f) { c.level = c.target; continue; }
            float step = 0.016f / 0.16f;
            c.level += (diff > 0.f ? 1.f : -1.f) * (std::min)(step, std::abs(diff));
            damage = damage.Union(DamageOf(c));
            moved = true;
        }

        if (moved) Paint(damage);

        s.r.ReadPixels(&inc, &iw, &ih);

        // 同一状态整帧重画，作为基准
        s.r.InvalidateAll();
        Paint(s.r.ClientRect());
        s.r.ReadPixels(&ref, &iw, &ih);

        DiffResult d = Compare(inc, ref, iw, ih);
        if (d.pixels) {
            ++badFrames;
            worst = (std::max)(worst, d.pixels);
            std::printf("FAIL  frame %2d  diff=%zu px  bbox=(%d,%d)-(%d,%d)\n", f, d.pixels, d.l, d.t,
                        d.r, d.b);
            if (badFrames <= 2) s.r.SavePng(L"damage-bad.png");
        }
    }

    // 回到静止再比一次，确认稳定态没有被残留
    for (Card& c : s.cards) { c.level = 0.f; c.target = 0.f; }
    s.r.InvalidateAll();
    Paint(s.r.ClientRect());
    s.r.ReadPixels(&inc, &iw, &ih);
    s.r.InvalidateAll();
    Paint(s.r.ClientRect());
    s.r.ReadPixels(&ref, &iw, &ih);
    DiffResult steady = Compare(inc, ref, iw, ih);

    // 额外：悬停一张卡时，它的阴影会不会改变"旁边卡片"的实际像素
    for (Card& c : s.cards) { c.level = 0.f; c.target = 0.f; }
    s.r.InvalidateAll();
    Paint(s.r.ClientRect());
    std::vector<uint8_t> restPix;
    s.r.ReadPixels(&restPix, &iw, &ih);

    s.cards[1].level = 1.f;
    s.cards[1].target = 1.f;
    s.r.InvalidateAll();
    Paint(s.r.ClientRect());
    std::vector<uint8_t> hoverPix;
    s.r.ReadPixels(&hoverPix, &iw, &ih);

    struct RegionStat { size_t changed = 0; int maxDelta = 0; };
    auto region = [&](const Rect& rc) {
        RegionStat st;
        for (int y = (int)rc.T(); y < (int)rc.B(); ++y) {
            for (int x = (int)rc.L(); x < (int)rc.R(); ++x) {
                size_t o = ((size_t)y * iw + x) * 4;
                int d = 0;
                for (int c = 0; c < 3; ++c) d = (std::max)(d, std::abs((int)hoverPix[o+c] - (int)restPix[o+c]));
                if (d) { ++st.changed; st.maxDelta = (std::max)(st.maxDelta, d); }
            }
        }
        return st;
    };

    RegionStat self = region(s.cards[1].rect);
    RegionStat right = region(s.cards[2].rect);
    RegionStat below = region(s.cards[4].rect);
    RegionStat farCard = region(s.cards[5].rect);

    std::printf("\nneighbour pixels changed by hover shadow:\n");
    std::printf("  hovered card : %zu px, max delta %d\n", self.changed, self.maxDelta);
    std::printf("  right card   : %zu px, max delta %d\n", right.changed, right.maxDelta);
    std::printf("  below card   : %zu px, max delta %d\n", below.changed, below.maxDelta);
    std::printf("  far card     : %zu px, max delta %d\n", farCard.changed, farCard.maxDelta);    std::printf("\nframes=%d bad=%d worst=%zu px  steady-diff=%zu px\n", kFrames, badFrames, worst,
                steady.pixels);
    std::printf("%s\n", badFrames == 0 && steady.pixels == 0 ? "ALL PASS" : "FAILED");
    return badFrames == 0 && steady.pixels == 0 ? 0 : 1;
}
