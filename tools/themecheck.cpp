// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// 主题层自检：三级级联、xml 覆盖、代码压制 xml、热重载、样式快照、高度过渡。

#include "xgui/Control.h"
#include "xgui/Style.h"
#include "xgui/Theme.h"
#include "xgui/packs/Fluent2.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

using namespace xgui;

static int g_fails = 0;

static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fails;
}

static void WriteFile(const char* path, const std::string& text) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f << text;
}

class Probe : public Control {
public:
    Probe() : Control("Button") {}

    Size Measure(const Size& available, Renderer*) override {
        return Size{ available.w < 100.f ? available.w : 100.f, 32.f };
    }
    void Paint(Renderer&, DrawList&, const StyleSnapshot&) override {}
    void OnStyleChanged() override {
        radius = Style().Number("radius", -1.f);
        ++changes;
    }

    float radius = -1.f;
    int changes = 0;
};

int main() {
    // 1. 预设层
    Theme theme;
    ApplyFluent2(theme);
    Check(std::fabs(theme.Number("card.radius", -1.f) - 4.f) < 1e-4f, "preset: card.radius = 4");
    Check(theme.OriginOf("card.radius") == Origin::Preset, "preset origin is Preset");
    Check(std::fabs(theme.Number("radius.control", -1.f) - 2.f) < 1e-4f,
          "preset: radius.control = 2");

    // 2. xml 覆盖预设（含分组嵌套、颜色、故意写坏一个 token）
    const std::string xml1 =
        "<?xml version=\"1.0\"?>\n"
        "<theme name=\"probe\">\n"
        "  <group name=\"card\">\n"
        "    <token name=\"radius\" type=\"number\" value=\"6\"/>\n"
        "    <token name=\"surface\" value=\"#FFFFFF\"/>\n"
        "  </group>\n"
        "  <token name=\"button.radius\" type=\"number\" value=\"5\"/>\n"
        "  <token name=\"core.motion.fast\" type=\"number\" value=\"120\"/>\n"
        "  <token name=\"broken.token\" type=\"number\" value=\"abc\"/>\n"
        "</theme>\n";
    std::string err;
    bool ok = theme.LoadXml(xml1, &err, true);
    Check(std::fabs(theme.Number("card.radius", -1.f) - 6.f) < 1e-4f, "xml overrides preset: 6");
    Check(theme.OriginOf("card.radius") == Origin::Xml, "origin switches to Xml");
    Check(std::fabs(theme.Number("button.radius", -1.f) - 5.f) < 1e-4f, "xml: button.radius = 5");
    Check(std::fabs(theme.Number("core.motion.fast", -1.f) - 120.f) < 1e-4f,
          "xml: core.motion.fast = 120");
    Check(!ok && err.find("broken.token") != std::string::npos,
          "bad token reported, good tokens still applied");

    // 3. 代码声明压制 xml
    theme.SetNumber("button.radius", 3.0, Origin::Code);
    Check(std::fabs(theme.Number("button.radius", -1.f) - 3.f) < 1e-4f, "code beats xml: 3");
    Check(theme.OriginOf("button.radius") == Origin::Code, "origin is Code");

    std::string warnText;
    theme.SetWarnHandler([&](const std::string& s) { warnText += s + "\n"; });
    theme.LoadXml(xml1, nullptr, true);   // 重新加载：xml 又写 button.radius=5
    Check(std::fabs(theme.Number("button.radius", -1.f) - 3.f) < 1e-4f,
          "xml reload cannot override code");
    Check(warnText.find("button.radius") != std::string::npos, "warning emitted for shadowed token");

    // 4. 文件加载与热重载
    const char* path = "theme-test.xml";
    WriteFile(path, "<theme>\n <token name=\"card.radius\" value=\"5\"/>\n"
                    " <token name=\"card.surface\" value=\"#FBFBFB\"/>\n</theme>\n");
    uint32_t v0 = theme.Version();
    Check(theme.LoadXmlFile(L"theme-test.xml", &err), "LoadXmlFile succeeds");
    Check(theme.Version() > v0, "version bumped after load");
    Check(std::fabs(theme.Number("card.radius", -1.f) - 5.f) < 1e-4f, "file token applies");

    WriteFile(path, "<theme>\n <token name=\"card.radius\" value=\"8\"/>\n"
                    " <token name=\"card.surface\" value=\"#FAFAFA\"/>\n</theme>\n");
    uint32_t v1 = theme.Version();
    Check(theme.ReloadXml(&err), "ReloadXml succeeds");
    Check(theme.Version() > v1, "version bumped after hot reload");
    Check(std::fabs(theme.Number("card.radius", -1.f) - 8.f) < 1e-4f, "hot reload picks new value");
    Check(std::fabs(theme.Number("button.radius", -1.f) - 3.f) < 1e-4f,
          "code token survives hot reload");

    // 5. 样式快照与命名空间回退
    StyleSnapshot cardStyle(&theme, "card", theme.Version());
    Check(std::fabs(cardStyle.Number("radius", -1.f) - 8.f) < 1e-4f, "snapshot: card.radius = 8");
    Check(cardStyle.HasKey("surface"), "snapshot: card.surface exists");
    Check(std::fabs(cardStyle.Number("stroke.width", -1.f) - 1.f) < 1e-4f,
          "snapshot falls back to global token");
    Check(std::fabs(cardStyle.Number("nope", 7.f) - 7.f) < 1e-4f, "snapshot: missing uses fallback");

    StyleSnapshot btnStyle(&theme, "button", theme.Version());
    Check(std::fabs(btnStyle.Number("radius", -1.f) - 3.f) < 1e-4f, "snapshot: button.radius = 3");

    // 6. 控件：样式懒重建 + 高度过渡
    Probe probe;
    probe.AttachTheme(&theme);
    probe.SetElevation(ElevationMap{ 0.f, 1.f, 0.f, 0.f, 0.f });
    probe.SetElevationMotion(160.f);

    const StyleSnapshot& st = probe.Style();
    Check(probe.changes == 1 && std::fabs(probe.radius - 3.f) < 1e-4f, "OnStyleChanged resolves once");
    probe.Style();
    Check(probe.changes == 1, "style snapshot cached while version unchanged");

    theme.SetNumber("button.radius", 4.0, Origin::Code);
    probe.Style();
    Check(probe.changes == 2 && std::fabs(probe.radius - 4.f) < 1e-4f, "theme change rebuilds snapshot");

    probe.SetStateBit(ControlState::Hovered, true);
    Check(std::fabs(probe.LevelTarget() - 1.f) < 1e-4f, "hover raises level target to 1");
    probe.TickAnimation(0.08f);
    // 走的是减速曲线，80ms（t=0.5）时不该是 0.5，而是曲线值
    Check(std::fabs(probe.Level() - probe.ElevationEase().Eval(0.5f)) < 1e-3f,
          "half-way follows the easing curve");
    probe.TickAnimation(0.08f);
    Check(std::fabs(probe.Level() - 1.f) < 1e-3f, "settles at 1 after 160ms");
    Check(!probe.TickAnimation(0.016f), "no repaint needed once settled");

    probe.SetStateBit(ControlState::Pressed, true);
    Check(std::fabs(probe.LevelTarget() - 0.f) < 1e-4f, "pressed overrides hovered");
    probe.SetStateBit(ControlState::Disabled, true);
    Check(std::fabs(probe.LevelTarget() - 0.f) < 1e-4f, "disabled has highest priority");

    // 7. 空主题：核心不依赖任何预设包
    Theme bare;
    bare.SetNumber("anything", 2.0, Origin::Code);
    Check(std::fabs(bare.Number("anything", -1.f) - 2.f) < 1e-4f, "core works without any pack");
    Check(std::fabs(bare.Number("card.radius", 9.f) - 9.f) < 1e-4f,
          "no preset: caller fallback used");

    std::printf("\n%s (%d failure%s)\n", g_fails == 0 ? "ALL PASS" : "FAILED", g_fails,
                g_fails == 1 ? "" : "s");
    return g_fails == 0 ? 0 : 1;
}
