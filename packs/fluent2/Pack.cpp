// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#include "xgui/packs/Fluent2.h"
#include "xgui/Typography.h"

#include <string>

namespace xgui {

void ApplyFluent2(Theme& theme) {
    const Origin P = Origin::Preset;

    // 表面与文本（浅色主题参考值）
    theme.SetColor("surface.base", Color::Hex(0xFFF3F3F3), P);
    theme.SetColor("surface.card", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("surface.overlay", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("surface.accent", Color::Hex(0xFF0F6CBD), P);

    theme.SetColor("text.primary", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("text.secondary", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("text.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("text.onAccent", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("stroke.subtle", Color::Hex(0xFFE0E0E0), P);
    theme.SetColor("focus.ring", Color::Hex(0xFF0F6CBD), P);

    // 集合视图（ListView/GridView）与滚动条
    theme.SetColor("item.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("item.selected", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("item.accent", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("text.tertiary", Color::Hex(0xFF808080), P);
    theme.SetColor("scrollbar.thumb", Color::Hex(0x66000000), P);
    theme.SetColor("scrollbar.thumb.hover", Color::Hex(0x99000000), P);

    // 圆角档位（规范：None 0 / Small 2 / Medium 4 / Large 8 / X-Large 12 / Circle 50%）
    theme.SetNumber("radius.none", 0.0, P);
    theme.SetNumber("radius.small", 2.0, P);
    theme.SetNumber("radius.medium", 4.0, P);
    theme.SetNumber("radius.large", 8.0, P);
    theme.SetNumber("radius.xlarge", 12.0, P);
    theme.SetNumber("radius.circle", 999.0, P);

    // 组件级圆角。按钮/输入走用户偏好 2px，卡片与浮层按规范 4 / 8
    theme.SetNumber("radius.control", 2.0, P);
    theme.SetNumber("radius.card", 4.0, P);
    theme.SetNumber("radius.overlay", 8.0, P);
    theme.SetNumber("radius.pill", 999.0, P);

    theme.SetNumber("button.radius", 2.0, P);
    theme.SetNumber("input.radius", 2.0, P);
    theme.SetNumber("card.radius", 4.0, P);
    theme.SetNumber("dialog.radius", 8.0, P);
    theme.SetNumber("badge.radius", 4.0, P);
    theme.SetNumber("tag.radius", 4.0, P);

    theme.SetNumber("stroke.width", 1.0, P);

    // 动效时长（毫秒）
    theme.SetNumber("core.motion.fast", 150.0, P);
    theme.SetNumber("core.motion.normal", 300.0, P);
    theme.SetNumber("core.motion.slow", 500.0, P);

    // 字体
    theme.SetText("core.font.family", L"Segoe UI Variable Text", P);
    theme.SetNumber("core.font.size", 14.0, P);
    theme.SetNumber("core.font.weight", 400.0, P);

    // 阴影档位：n 是环境阴影的 blur 直径（Fluent 取 2/4/8/16/28/64）
    // 每档由 key + ambient 两层合成，不再单独暴露 sigma/dy
    theme.SetNumber("shadow.card.n", 2.0, P);
    theme.SetNumber("shadow.hover.n", 16.0, P);
    theme.SetNumber("shadow.overlay.n", 28.0, P);
    theme.SetNumber("shadow.flyout.n", 64.0, P);

    // ---- M3 地基组件 ----
    // 字体阶梯：16 个角色，字重区分 regular/semibold/bold。
    // 数值来自 Typography.h 的内建 ramp，主题里写成 token 只是为了能被 xml/代码覆盖。
    for (int i = 0; i < (int)TypeRole::Count; ++i) {
        TypeRole r = (TypeRole)i;
        TypeStyle ts = TypeStyleFor(r);
        std::string k = std::string("type.") + TypeRoleKey(r);
        theme.SetNumber((k + ".size").c_str(), ts.size, P);
        theme.SetNumber((k + ".line").c_str(), ts.line, P);
        theme.SetNumber((k + ".weight").c_str(), (double)ts.weight, P);
    }

    // 图标：系统自带图标字体，Win11 是 Segoe Fluent Icons，Win10 回落 MDL2
    theme.SetText("icon.font", L"Segoe Fluent Icons", P);
    // 官方图标的私有字体文件（相对 exe）。族名由字体自己给，这里只约定文件名
    theme.SetText("icon.file.regular", L"icons.ttf", P);
    theme.SetText("icon.file.filled", L"icons-filled.ttf", P);
    theme.SetNumber("icon.size", 16.0, P);
    theme.SetColor("icon.color", Color::Hex(0xFF1B1B1B), P);

    theme.SetColor("divider.color", Color::Hex(0xFFE0E0E0), P);
    theme.SetNumber("divider.thickness", 1.0, P);
    theme.SetNumber("divider.inset", 0.0, P);

    theme.SetColor("badge.bg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("badge.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetNumber("badge.minHeight", 16.0, P);
    theme.SetNumber("badge.paddingH", 5.0, P);
    theme.SetNumber("badge.dotSize", 8.0, P);
    theme.SetNumber("badge.font.size", 11.0, P);
    theme.SetNumber("badge.font.weight", 600.0, P);

    theme.SetColor("tag.bg", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("tag.bg.hover", Color::Hex(0xFFE6E6E6), P);
    theme.SetColor("tag.bg.selected", Color::Hex(0xFFE0EBF5), P);
    theme.SetColor("tag.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("tag.fg.selected", Color::Hex(0xFF0F548C), P);
    theme.SetNumber("tag.paddingH", 6.0, P);
    theme.SetNumber("tag.gap", 4.0, P);
    theme.SetNumber("tag.glyph.size", 10.0, P);
    theme.SetNumber("tag.font.size", 12.0, P);

    theme.SetColor("avatar.bg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("avatar.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetNumber("avatar.size", 32.0, P);
    theme.SetNumber("avatar.radius", 4.0, P);
    theme.SetNumber("avatar.font.size", 14.0, P);
    theme.SetNumber("avatar.font.weight", 600.0, P);

    theme.SetColor("skeleton.bg", Color::Hex(0xFFE6E6E6), P);
    theme.SetNumber("skeleton.height", 16.0, P);
    theme.SetNumber("skeleton.radius", 4.0, P);
    theme.SetNumber("skeleton.minAlpha", 0.35, P);
    theme.SetNumber("skeleton.maxAlpha", 0.85, P);
    theme.SetNumber("skeleton.speed", 1.1, P);

    theme.SetColor("spinner.color", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("spinner.track", Color::Hex(0x16000000), P);
    theme.SetNumber("spinner.size", 20.0, P);
    theme.SetNumber("spinner.stroke", 2.0, P);
    theme.SetNumber("spinner.speed", 540.0, P);
    theme.SetNumber("spinner.sweep", 270.0, P);

    // ProgressRing / ProgressBar
    theme.SetColor("progressring.color", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("progressring.track", Color::Hex(0x1F000000), P);
    theme.SetNumber("progressring.size", 32.0, P);
    theme.SetNumber("progressring.stroke", 3.0, P);
    theme.SetColor("progressbar.color", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("progressbar.track", Color::Hex(0xFFE5E5E5), P);
    theme.SetColor("progressbar.error", Color::Hex(0xFFC42B1C), P);
    theme.SetNumber("progressbar.height", 3.0, P);
    theme.SetNumber("progressbar.radius", 1.5, P);

    // AppBarButton 家族（命令条）
    theme.SetColor("appbar.bg", Color::Transparent(), P);
    theme.SetColor("appbar.bg.hover", Color::Hex(0x0D000000), P);
    theme.SetColor("appbar.bg.pressed", Color::Hex(0x15000000), P);
    theme.SetColor("appbar.bg.checked", Color::Hex(0x190F6CBD), P);
    theme.SetColor("appbar.bg.checked.hover", Color::Hex(0x290F6CBD), P);
    theme.SetColor("appbar.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("appbar.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("appbar.fg.checked", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("appbar.focusRing", Color::Hex(0xFF1B1B1B), P);
    theme.SetNumber("appbar.radius", 4.0, P);
    theme.SetNumber("appbar.paddingH", 4.0, P);
    theme.SetNumber("appbar.minWidth", 64.0, P);
    theme.SetNumber("appbar.minHeight", 48.0, P);
    theme.SetNumber("appbar.icon.size", 16.0, P);
    theme.SetNumber("appbar.label.size", 12.0, P);
    theme.SetNumber("appbar.label.line", 16.0, P);
    theme.SetNumber("appbar.gap", 6.0, P);
    theme.SetColor("appbarseparator.color", Color::Hex(0xFFC6C6C6), P);
    theme.SetNumber("appbarseparator.thickness", 1.0, P);
    theme.SetNumber("appbarseparator.extent", 24.0, P);

    // ---- M4 输入组件 ----
    // Button 基座（secondary 语义）。变体只覆盖差异，其余回落这里
    theme.SetColor("button.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("button.bg.hover", Color::Hex(0xFFEBEBEB), P);
    theme.SetColor("button.bg.pressed", Color::Hex(0xFFE0E0E0), P);
    theme.SetColor("button.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("button.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("button.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    // 按下时底色压深了，文字跟着让一档，不然字像浮在深底上
    theme.SetColor("button.fg.pressed", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("button.stroke", Color::Hex(0xFFD1D1D1), P);
    theme.SetColor("button.stroke.hover", Color::Hex(0xFFC0C0C0), P);
    theme.SetColor("button.stroke.disabled", Color::Hex(0xFFE5E5E5), P);
    theme.SetColor("button.focusRing", Color::Hex(0xFF1B1B1B), P);
    theme.SetNumber("button.paddingH", 12.0, P);
    theme.SetNumber("button.minHeight", 32.0, P);
    theme.SetNumber("button.gap", 10.0, P);
    theme.SetNumber("button.icon.size", 16.0, P);
    theme.SetNumber("button.font.size", 14.0, P);
    theme.SetNumber("button.font.weight", 400.0, P);
    theme.SetNumber("button.font.line", 20.0, P);
    theme.SetText("button.icon.file.regular", L"icons.ttf", P);
    theme.SetText("button.icon.file.filled", L"icons-filled.ttf", P);

    theme.SetColor("button.primary.bg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("button.primary.bg.hover", Color::Hex(0xFF115EA3), P);
    // Fluent 官方的 AccentFillColorTertiary 是 #0C3B5E，压得太狠，按下的一瞬间
    // 整块按钮像掉进洞里。这里停在 hover 往下再走一步的位置
    theme.SetColor("button.primary.bg.pressed", Color::Hex(0xFF0E5290), P);
    theme.SetColor("button.primary.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("button.primary.fg", Color::Hex(0xFFFFFFFF), P);
    // 强调色底上不能跟着变浅灰，白字要保住
    theme.SetColor("button.primary.fg.pressed", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("button.primary.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("button.primary.stroke", Color::Transparent(), P);
    theme.SetColor("button.primary.stroke.hover", Color::Transparent(), P);

    theme.SetColor("button.subtle.bg", Color::Transparent(), P);
    theme.SetColor("button.subtle.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("button.subtle.bg.pressed", Color::Hex(0xFFE0E0E0), P);
    theme.SetColor("button.subtle.bg.disabled", Color::Transparent(), P);
    theme.SetColor("button.subtle.stroke", Color::Transparent(), P);
    theme.SetColor("button.subtle.stroke.hover", Color::Transparent(), P);

    theme.SetColor("button.transparent.bg", Color::Transparent(), P);
    theme.SetColor("button.transparent.bg.hover", Color::Hex(0x0D000000), P);
    theme.SetColor("button.transparent.bg.pressed", Color::Hex(0x1A000000), P);
    theme.SetColor("button.transparent.bg.disabled", Color::Transparent(), P);
    theme.SetColor("button.transparent.stroke", Color::Transparent(), P);
    theme.SetColor("button.transparent.stroke.hover", Color::Transparent(), P);

    theme.SetColor("link.fg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("link.fg.hover", Color::Hex(0xFF115EA3), P);
    theme.SetColor("link.fg.visited", Color::Hex(0xFF8764C6), P);
    theme.SetColor("link.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetNumber("link.underline", 1.0, P);
    theme.SetNumber("link.font.size", 14.0, P);
    theme.SetNumber("link.font.line", 20.0, P);

    theme.SetColor("checkbox.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("checkbox.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("checkbox.bg.pressed", Color::Hex(0xFFEBEBEB), P);
    theme.SetColor("checkbox.bg.checked", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("checkbox.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("checkbox.border", Color::Hex(0xFF868686), P);
    theme.SetColor("checkbox.border.hover", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("checkbox.border.disabled", Color::Hex(0xFFD6D6D6), P);
    theme.SetColor("checkbox.check.color", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("checkbox.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("checkbox.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetNumber("checkbox.box.size", 20.0, P);
    theme.SetNumber("checkbox.radius", 2.0, P);
    theme.SetNumber("checkbox.gap", 8.0, P);
    theme.SetNumber("checkbox.font.size", 14.0, P);
    theme.SetNumber("checkbox.font.line", 20.0, P);
    theme.SetColor("checkbox.focusRing", Color::Hex(0xFF1B1B1B), P);

    theme.SetColor("radio.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("radio.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("radio.bg.pressed", Color::Hex(0xFFEBEBEB), P);
    theme.SetColor("radio.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("radio.border", Color::Hex(0xFF868686), P);
    theme.SetColor("radio.border.hover", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("radio.border.disabled", Color::Hex(0xFFD6D6D6), P);
    theme.SetColor("radio.dot", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("radio.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("radio.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetNumber("radio.size", 20.0, P);
    theme.SetNumber("radio.dot.ratio", 0.42, P);
    theme.SetNumber("radio.gap", 8.0, P);
    theme.SetNumber("radio.font.size", 14.0, P);
    theme.SetNumber("radio.font.line", 20.0, P);
    theme.SetColor("radio.focusRing", Color::Hex(0xFF1B1B1B), P);

    // Switch
    theme.SetColor("switch.track", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("switch.track.hover", Color::Hex(0xFFE8E8E8), P);
    theme.SetColor("switch.track.pressed", Color::Hex(0xFFDCDCDC), P);
    theme.SetColor("switch.track.on", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("switch.track.on.hover", Color::Hex(0xFF115EA3), P);
    theme.SetColor("switch.track.on.pressed", Color::Hex(0xFF0C3B5E), P);
    theme.SetColor("switch.track.disabled", Color::Hex(0xFFE5E5E5), P);
    theme.SetColor("switch.thumb", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("switch.thumb.on", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("switch.thumb.disabled", Color::Hex(0xFF9E9E9E), P);
    theme.SetColor("switch.border", Color::Hex(0xFF868686), P);
    theme.SetColor("switch.border.on", Color::Hex(0xFF0F6CBD), P);
    theme.SetNumber("switch.track.width", 40.0, P);
    theme.SetNumber("switch.track.height", 20.0, P);
    theme.SetNumber("switch.thumb.radius", 7.0, P);
    theme.SetNumber("switch.motion", 150.0, P);

    // Slider
    theme.SetColor("slider.track", Color::Hex(0xFFE0E0E0), P);
    theme.SetColor("slider.track.hover", Color::Hex(0xFFD6D6D6), P);
    theme.SetColor("slider.fill", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("slider.fill.hover", Color::Hex(0xFF115EA3), P);
    theme.SetColor("slider.fill.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("slider.thumb", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("slider.thumb.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("slider.thumb.border", Color::Hex(0xFF868686), P);
    theme.SetNumber("slider.track.height", 4.0, P);
    theme.SetNumber("slider.thumb.radius", 10.0, P);
    theme.SetNumber("slider.minWidth", 220.0, P);

    // Input / Search / Spin / Field
    theme.SetColor("input.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("input.bg.hover", Color::Hex(0xFFFAFAFA), P);
    theme.SetColor("input.bg.focus", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("input.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("input.stroke", Color::Hex(0xFFD1D1D1), P);
    theme.SetColor("input.stroke.hover", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("input.stroke.focus", Color::Hex(0xFFD1D1D1), P);
    theme.SetColor("input.stroke.disabled", Color::Hex(0xFFE5E5E5), P);
    theme.SetColor("input.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("input.fg.placeholder", Color::Hex(0xFF707070), P);
    theme.SetColor("input.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("input.accent", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("input.sel", Color::Hex(0x40007BD5), P);
    theme.SetColor("input.caret", Color::Hex(0xFF1B1B1B), P);
    theme.SetNumber("input.padX", 10.0, P);
    theme.SetNumber("input.padY", 6.0, P);
    theme.SetNumber("input.radius", 4.0, P);
    theme.SetNumber("input.line", 20.0, P);
    theme.SetNumber("input.underline", 2.0, P);
    theme.SetNumber("input.font.size", 14.0, P);

    theme.SetColor("search.icon", Color::Hex(0xFF707070), P);
    theme.SetColor("search.clear", Color::Hex(0xFF707070), P);
    theme.SetNumber("search.leading", 26.0, P);
    theme.SetNumber("search.trailing", 26.0, P);

    theme.SetColor("spin.button", Color::Hex(0xFF424242), P);
    theme.SetColor("spin.button.hover", Color::Hex(0xFF1B1B1B), P);
    theme.SetNumber("spin.trailing", 24.0, P);
    theme.SetNumber("spin.arrow", 9.0, P);

    theme.SetColor("field.label", Color::Hex(0xFF424242), P);
    theme.SetColor("field.helper", Color::Hex(0xFF707070), P);
    theme.SetColor("field.error", Color::Hex(0xFFC42B1C), P);
    theme.SetNumber("field.gap", 4.0, P);
    theme.SetNumber("field.helperGap", 4.0, P);

    // 按钮家族
    theme.SetColor("button.checked.bg", Color::Hex(0x190F6CBD), P);
    theme.SetColor("button.checked.bg.hover", Color::Hex(0x290F6CBD), P);
    theme.SetColor("button.checked.bg.pressed", Color::Hex(0x3B0F6CBD), P);
    theme.SetColor("button.checked.fg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("button.checked.stroke", Color::Hex(0xFF0F6CBD), P);
    theme.SetNumber("dropdown.arrow", 12.0, P);

    theme.SetColor("splitbutton.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("splitbutton.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("splitbutton.bg.pressed", Color::Hex(0xFFE8E8E8), P);
    theme.SetColor("splitbutton.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("splitbutton.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("splitbutton.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("splitbutton.stroke", Color::Hex(0xFFD1D1D1), P);
    theme.SetColor("splitbutton.stroke.hover", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("splitbutton.focusRing", Color::Hex(0xFF1B1B1B), P);
    theme.SetNumber("splitbutton.radius", 4.0, P);
    theme.SetNumber("splitbutton.paddingH", 12.0, P);
    theme.SetNumber("splitbutton.minHeight", 32.0, P);
    theme.SetNumber("splitbutton.drop.width", 32.0, P);
    theme.SetNumber("splitbutton.drop.arrow", 12.0, P);
    theme.SetNumber("splitbutton.icon.size", 16.0, P);
    theme.SetNumber("splitbutton.gap", 8.0, P);

    // 字段家族
    theme.SetNumber("numberbox.button.width", 22.0, P);
    theme.SetNumber("numberbox.arrow", 9.0, P);
    theme.SetColor("numberbox.button", Color::Hex(0xFF424242), P);
    theme.SetColor("numberbox.button.hover", Color::Hex(0xFF1B1B1B), P);

    theme.SetColor("suggest.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("suggest.stroke", Color::Hex(0xFFE0E0E0), P);
    theme.SetColor("suggest.item.hover", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("suggest.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetNumber("suggest.item.height", 32.0, P);
    theme.SetNumber("suggest.gap", 4.0, P);

    // 窗口壳：导航栏与窗底同色，内容区是压在上面的一张卡片（右/下溢出，只露左上圆角）
    theme.SetColor("shell.bg", Color::Hex(0xFFF3F3F3), P);
    theme.SetColor("shell.card", Color::Hex(0xFFF9F9F9), P);
    theme.SetColor("shell.card.stroke", Color::Hex(0xFFE5E5E5), P);

    theme.SetColor("nav.bg", Color::Hex(0x00000000), P);
    theme.SetColor("nav.item.hover", Color::Hex(0x06000000), P);
    theme.SetColor("nav.item.selected", Color::Hex(0x0A000000), P);
    theme.SetColor("nav.item.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("nav.item.fg.selected", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("nav.accent", Color::Hex(0xFF0F6CBD), P);
    theme.SetNumber("nav.padX", 8.0, P);
    theme.SetNumber("nav.padY", 8.0, P);
    theme.SetNumber("nav.item.height", 36.0, P);
    theme.SetNumber("nav.radius", 4.0, P);
    theme.SetNumber("nav.bar.width", 3.0, P);
    theme.SetNumber("nav.bar.inset", 6.0, P);
    theme.SetNumber("nav.icon.size", 16.0, P);
    theme.SetNumber("nav.gap", 10.0, P);
    theme.SetNumber("nav.font.size", 14.0, P);
    theme.SetNumber("nav.font.line", 20.0, P);

    // 浮层（菜单 / 下拉 / 对话框共用卡片）
    theme.SetColor("popup.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("popup.bg.dark", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("popup.stroke", Color::Hex(0x14000000), P);
    theme.SetNumber("popup.radius", 8.0, P);
    theme.SetNumber("popup.pad", 8.0, P);

    // 菜单
    theme.SetColor("menu.item.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("menu.item.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("menu.item.hover", Color::Hex(0x0F000000), P);
    theme.SetColor("menu.check.fg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("menu.danger.fg", Color::Hex(0xFFC42B1C), P);
    theme.SetColor("menu.sep", Color::Hex(0x14000000), P);
    theme.SetNumber("menu.pad.x", 4.0, P);
    theme.SetNumber("menu.pad.y", 4.0, P);
    theme.SetNumber("menu.item.height", 32.0, P);
    theme.SetNumber("menu.item.padX", 12.0, P);
    theme.SetNumber("menu.icon.size", 16.0, P);
    theme.SetNumber("menu.gap", 10.0, P);
    theme.SetNumber("menu.shortcut.gap", 24.0, P);
    theme.SetNumber("menu.sep.height", 9.0, P);
    theme.SetNumber("menu.font.size", 14.0, P);
    theme.SetNumber("menu.shortcut.size", 12.0, P);

    // 下拉框
    theme.SetColor("combo.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("combo.bg.hover", Color::Hex(0xFFF9F9F9), P);
    theme.SetColor("combo.bg.pressed", Color::Hex(0xFFF3F3F3), P);
    theme.SetColor("combo.bg.disabled", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("combo.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("combo.fg.placeholder", Color::Hex(0xFF8A8A8A), P);
    theme.SetColor("combo.stroke", Color::Hex(0xFFD6D6D6), P);
    theme.SetColor("combo.stroke.hover", Color::Hex(0xFFB4B4B4), P);
    theme.SetColor("combo.focusRing", Color::Hex(0xFF1B1B1B), P);
    theme.SetNumber("combo.radius", 4.0, P);
    theme.SetNumber("combo.paddingH", 12.0, P);
    theme.SetNumber("combo.minHeight", 32.0, P);
    theme.SetNumber("combo.chevron.size", 12.0, P);
    theme.SetNumber("combo.gap", 8.0, P);
    theme.SetNumber("combo.font.size", 14.0, P);
    theme.SetNumber("combo.font.line", 20.0, P);
    // 消息条
    theme.SetColor("bar.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("bar.fg.sub", Color::Hex(0xFF4A4A4A), P);
    theme.SetColor("bar.close.fg", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("bar.action.fg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("bar.info.bg", Color::Hex(0xFFF3F6FC), P);
    theme.SetColor("bar.info.accent", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("bar.success.bg", Color::Hex(0xFFF0FAF1), P);
    theme.SetColor("bar.success.accent", Color::Hex(0xFF0E7A0D), P);
    theme.SetColor("bar.warning.bg", Color::Hex(0xFFFFF8ED), P);
    theme.SetColor("bar.warning.accent", Color::Hex(0xFFB86000), P);
    theme.SetColor("bar.error.bg", Color::Hex(0xFFFDF3F2), P);
    theme.SetColor("bar.error.accent", Color::Hex(0xFFC42B1C), P);
    theme.SetNumber("bar.radius", 4.0, P);
    theme.SetNumber("bar.paddingH", 12.0, P);
    theme.SetNumber("bar.paddingV", 10.0, P);
    theme.SetNumber("bar.icon.size", 16.0, P);
    theme.SetNumber("bar.gap", 12.0, P);
    theme.SetNumber("bar.title.size", 14.0, P);
    theme.SetNumber("bar.text.size", 13.0, P);

    // 工具提示
    theme.SetColor("tooltip.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("tooltip.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("tooltip.stroke", Color::Hex(0xFFE0E0E0), P);
    theme.SetNumber("tooltip.radius", 4.0, P);
    theme.SetNumber("tooltip.paddingH", 8.0, P);
    theme.SetNumber("tooltip.paddingV", 4.0, P);
    theme.SetNumber("tooltip.font.size", 12.0, P);
    theme.SetNumber("tooltip.font.line", 16.0, P);

    // 对话框
    theme.SetColor("dialog.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("dialog.title.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("dialog.text.fg", Color::Hex(0xFF424242), P);
    theme.SetColor("dialog.scrim", Color::Hex(0x4D000000), P);
    theme.SetColor("dialog.primary.bg", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("dialog.primary.bg.hover", Color::Hex(0xFF115EA3), P);
    theme.SetColor("dialog.primary.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("dialog.close.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("dialog.close.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("dialog.close.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("dialog.close.stroke", Color::Hex(0xFFD6D6D6), P);
    theme.SetNumber("dialog.radius", 8.0, P);
    theme.SetNumber("dialog.padding", 24.0, P);
    theme.SetNumber("dialog.title.size", 18.0, P);
    theme.SetNumber("dialog.text.size", 13.0, P);
    // 深色主题要用的细项（浅色值）：控件里原来写死在这几处，得先有 token 才能跟着换
    theme.SetColor("combo.chevron", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("combo.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("input.icon", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("input.icon.hover", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("numberbox.button.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("bar.close.fg.hover", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("timepicker.stroke.disabled", Color::Hex(0xFFE5E5E5), P);
    theme.SetColor("timepicker.icon", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("datepicker.stroke.disabled", Color::Hex(0xFFE5E5E5), P);
    theme.SetColor("datepicker.icon", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("splitbutton.stroke.disabled", Color::Hex(0xFFE5E5E5), P);

    // 选择器家族（TimePicker / DatePicker / ColorPicker 及其下拉面板）
    theme.SetColor("flyout.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("flyout.stroke", Color::Hex(0xFFE0E0E0), P);
    theme.SetColor("flyout.row.hover", Color::Hex(0x0F000000), P);
    theme.SetColor("flyout.row.selected", Color::Hex(0x190F6CBD), P);
    theme.SetColor("flyout.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("flyout.fg.muted", Color::Hex(0xFF8A8A8A), P);

    theme.SetColor("timepicker.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("timepicker.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("timepicker.bg.pressed", Color::Hex(0xFFEDEDED), P);
    theme.SetColor("timepicker.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("timepicker.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("timepicker.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("timepicker.stroke", Color::Hex(0xFFD1D1D1), P);
    theme.SetColor("timepicker.stroke.hover", Color::Hex(0xFF9E9E9E), P);
    theme.SetColor("timepicker.focus", Color::Hex(0xFF1B1B1B), P);

    theme.SetColor("datepicker.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("datepicker.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("datepicker.bg.pressed", Color::Hex(0xFFEDEDED), P);
    theme.SetColor("datepicker.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("datepicker.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("datepicker.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("datepicker.stroke", Color::Hex(0xFFD1D1D1), P);
    theme.SetColor("datepicker.stroke.hover", Color::Hex(0xFF9E9E9E), P);
    theme.SetColor("datepicker.focus", Color::Hex(0xFF1B1B1B), P);

    theme.SetColor("colorpicker.bg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("colorpicker.bg.hover", Color::Hex(0xFFF5F5F5), P);
    theme.SetColor("colorpicker.bg.pressed", Color::Hex(0xFFEDEDED), P);
    theme.SetColor("colorpicker.bg.disabled", Color::Hex(0xFFF0F0F0), P);
    theme.SetColor("colorpicker.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("colorpicker.fg.disabled", Color::Hex(0xFFBDBDBD), P);
    theme.SetColor("colorpicker.stroke", Color::Hex(0xFFD1D1D1), P);
    theme.SetColor("colorpicker.stroke.hover", Color::Hex(0xFF9E9E9E), P);
    theme.SetColor("colorpicker.focus", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("colorpicker.stroke.disabled", Color::Hex(0xFFE5E5E5), P);

    theme.SetNumber("dialog.button.height", 32.0, P);

    // ---- TitleBar / Pager (窗口壳与分页) ----
    // 标题栏本身不画底色（透 Mica），只画字和三个系统键的悬停层。
    theme.SetColor("titlebar.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("titlebar.sub.fg", Color::Hex(0xFF6E6E6E), P);
    theme.SetColor("titlebar.button.hover", Color::Hex(0x0F000000), P);
    theme.SetColor("titlebar.button.press", Color::Hex(0x17000000), P);
    theme.SetColor("titlebar.close.hover", Color::Hex(0xFFC42B1C), P);
    theme.SetColor("titlebar.close.press", Color::Hex(0xFFB22A1E), P);
    theme.SetColor("titlebar.close.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetNumber("titlebar.height", 32.0, P);

    theme.SetColor("pager.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("pager.fg.current", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("pager.bg.current", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("pager.bg.hover", Color::Hex(0x0F000000), P);
    theme.SetColor("pager.bg.press", Color::Hex(0x17000000), P);
    theme.SetColor("pager.fg.ellipsis", Color::Hex(0xFF808080), P);
    theme.SetColor("pager.fg.disabled", Color::Hex(0xFFBDBDBD), P);

    theme.SetColor("pips.dot.rest", Color::Hex(0x33000000), P);
    theme.SetColor("pips.dot.active", Color::Hex(0xFF0F6CBD), P);
    theme.SetColor("pips.dot.hover", Color::Hex(0x66000000), P);
    theme.SetColor("pips.arrow.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("pips.fg.disabled", Color::Hex(0xFFBDBDBD), P);

    // ---- MenuBar / TabView ----
    theme.SetColor("menubar.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("menubar.fg.open", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("menubar.bg.hover", Color::Hex(0x0F000000), P);
    theme.SetColor("menubar.bg.press", Color::Hex(0x17000000), P);
    theme.SetColor("menubar.bg.open", Color::Hex(0x0F000000), P);

    theme.SetColor("tabview.fg", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("tabview.fg.selected", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("tabview.bg.hover", Color::Hex(0x0A000000), P);
    theme.SetColor("tabview.bg.press", Color::Hex(0x06000000), P);
    theme.SetColor("tabview.bg.selected", Color::Hex(0xFFF9F9F9), P);
    theme.SetColor("tabview.header.bg", Color::Hex(0xFFF3F3F3), P);
    theme.SetColor("tabview.separator", Color::Hex(0x14000000), P);
    theme.SetColor("tabview.close.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("tabview.close.bg.hover", Color::Hex(0x0A000000), P);
    theme.SetColor("tabview.add.fg", Color::Hex(0xFF1B1B1B), P);
    theme.SetColor("tabview.stroke", Color::Hex(0xFFE5E5E5), P);
}

void ApplyFluent2Dark(Theme& theme) {
    // 几何、字号、字重两份共用，先按浅色铺一遍，下面只换颜色。
    // 同 Origin 后写覆盖前写，所以浅色/深色来回切结果都是确定的。
    ApplyFluent2(theme);
    const Origin P = Origin::Preset;

    // ---- 表面与文本 ----
    // Fluent 2 深色：窗口底 #202020、卡片 #2B2B2B、强调色 #60CDFF（其上用黑字）
    theme.SetColor("surface.base", Color::Hex(0xFF202020), P);
    theme.SetColor("surface.card", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("surface.overlay", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("surface.accent", Color::Hex(0xFF60CDFF), P);

    theme.SetColor("text.primary", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("text.secondary", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("text.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("text.onAccent", Color::Hex(0xFF000000), P);

    theme.SetColor("stroke.subtle", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("focus.ring", Color::Hex(0xFFFFFFFF), P);

    // 集合视图（ListView/GridView）与滚动条
    theme.SetColor("item.hover", Color::Hex(0xFF2E2E2E), P);
    theme.SetColor("item.selected", Color::Hex(0xFF292929), P);
    theme.SetColor("item.accent", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("text.tertiary", Color::Hex(0xFF9A9A9A), P);
    theme.SetColor("scrollbar.thumb", Color::Hex(0x66FFFFFF), P);
    theme.SetColor("scrollbar.thumb.hover", Color::Hex(0x99FFFFFF), P);
    theme.SetColor("icon.color", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("divider.color", Color::Hex(0xFF2E2E2E), P);

    // ---- Badge / Tag / Avatar / Skeleton ----
    theme.SetColor("badge.bg", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("badge.fg", Color::Hex(0xFF000000), P);

    theme.SetColor("tag.bg", Color::Hex(0xFF2E2E2E), P);
    theme.SetColor("tag.bg.hover", Color::Hex(0xFF363636), P);
    theme.SetColor("tag.bg.selected", Color::Hex(0xFF1F3A52), P);
    theme.SetColor("tag.fg", Color::Hex(0xFFE8E8E8), P);
    theme.SetColor("tag.fg.selected", Color::Hex(0xFF9CD6FF), P);

    theme.SetColor("avatar.bg", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("avatar.fg", Color::Hex(0xFF000000), P);

    theme.SetColor("skeleton.bg", Color::Hex(0xFF2E2E2E), P);

    // ---- 进度 ----
    theme.SetColor("spinner.color", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("spinner.track", Color::Hex(0x1FFFFFFF), P);
    theme.SetColor("progressring.color", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("progressring.track", Color::Hex(0x24FFFFFF), P);
    theme.SetColor("progressbar.color", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("progressbar.track", Color::Hex(0xFF3A3A3A), P);
    theme.SetColor("progressbar.error", Color::Hex(0xFFFF99A4), P);

    // ---- AppBar ----
    theme.SetColor("appbar.bg.hover", Color::Hex(0x14FFFFFF), P);
    theme.SetColor("appbar.bg.pressed", Color::Hex(0x0AFFFFFF), P);
    theme.SetColor("appbar.bg.checked", Color::Hex(0x2960CDFF), P);
    theme.SetColor("appbar.bg.checked.hover", Color::Hex(0x3D60CDFF), P);
    theme.SetColor("appbar.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("appbar.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("appbar.fg.checked", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("appbar.focusRing", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("appbarseparator.color", Color::Hex(0xFF3D3D3D), P);

    // ---- Button ----
    theme.SetColor("button.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("button.bg.hover", Color::Hex(0xFF323232), P);
    // 深色底按下是"再压暗一点"，不是变亮
    theme.SetColor("button.bg.pressed", Color::Hex(0xFF232323), P);
    theme.SetColor("button.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("button.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("button.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("button.fg.pressed", Color::Hex(0xFFA6A6A6), P);
    theme.SetColor("button.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("button.stroke.hover", Color::Hex(0xFF4A4A4A), P);
    theme.SetColor("button.stroke.disabled", Color::Hex(0xFF2E2E2E), P);
    theme.SetColor("button.focusRing", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("button.primary.bg", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("button.primary.bg.hover", Color::Hex(0xFF4FC3F7), P);
    // 按下比 hover 再深一档，但别掉进洞里（浅色主题同款教训）
    theme.SetColor("button.primary.bg.pressed", Color::Hex(0xFF3DAEE0), P);
    theme.SetColor("button.primary.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("button.primary.fg", Color::Hex(0xFF000000), P);
    theme.SetColor("button.primary.fg.pressed", Color::Hex(0xFF000000), P);
    theme.SetColor("button.primary.fg.disabled", Color::Hex(0xFF5C5C5C), P);

    theme.SetColor("button.subtle.bg.hover", Color::Hex(0x14FFFFFF), P);
    theme.SetColor("button.subtle.bg.pressed", Color::Hex(0x0AFFFFFF), P);
    theme.SetColor("button.transparent.bg.hover", Color::Hex(0x14FFFFFF), P);
    theme.SetColor("button.transparent.bg.pressed", Color::Hex(0x0AFFFFFF), P);

    theme.SetColor("button.checked.bg", Color::Hex(0x2960CDFF), P);
    theme.SetColor("button.checked.bg.hover", Color::Hex(0x3D60CDFF), P);
    theme.SetColor("button.checked.bg.pressed", Color::Hex(0x1F60CDFF), P);
    theme.SetColor("button.checked.fg", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("button.checked.stroke", Color::Hex(0xFF60CDFF), P);

    // ---- 链接 ----
    theme.SetColor("link.fg", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("link.fg.hover", Color::Hex(0xFF9CD6FF), P);
    theme.SetColor("link.fg.visited", Color::Hex(0xFFC3A7FF), P);
    theme.SetColor("link.fg.disabled", Color::Hex(0xFF5C5C5C), P);

    // ---- Checkbox / Radio / Switch / Slider ----
    theme.SetColor("checkbox.bg", Color::Hex(0xFF1C1C1C), P);
    theme.SetColor("checkbox.bg.hover", Color::Hex(0xFF262626), P);
    theme.SetColor("checkbox.bg.pressed", Color::Hex(0xFF1A1A1A), P);
    theme.SetColor("checkbox.bg.checked", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("checkbox.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("checkbox.border", Color::Hex(0xFF8A8A8A), P);
    theme.SetColor("checkbox.border.hover", Color::Hex(0xFFB0B0B0), P);
    theme.SetColor("checkbox.border.disabled", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("checkbox.check.color", Color::Hex(0xFF000000), P);
    theme.SetColor("checkbox.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("checkbox.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("checkbox.focusRing", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("radio.bg", Color::Hex(0xFF1C1C1C), P);
    theme.SetColor("radio.bg.hover", Color::Hex(0xFF262626), P);
    theme.SetColor("radio.bg.pressed", Color::Hex(0xFF1A1A1A), P);
    theme.SetColor("radio.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("radio.border", Color::Hex(0xFF8A8A8A), P);
    theme.SetColor("radio.border.hover", Color::Hex(0xFFB0B0B0), P);
    theme.SetColor("radio.border.disabled", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("radio.dot", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("radio.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("radio.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("radio.focusRing", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("switch.track", Color::Hex(0xFF3A3A3A), P);
    theme.SetColor("switch.track.hover", Color::Hex(0xFF444444), P);
    theme.SetColor("switch.track.pressed", Color::Hex(0xFF303030), P);
    theme.SetColor("switch.track.on", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("switch.track.on.hover", Color::Hex(0xFF4FC3F7), P);
    theme.SetColor("switch.track.on.pressed", Color::Hex(0xFF3DAEE0), P);
    theme.SetColor("switch.track.disabled", Color::Hex(0xFF2A2A2A), P);
    theme.SetColor("switch.thumb", Color::Hex(0xFFD6D6D6), P);
    theme.SetColor("switch.thumb.on", Color::Hex(0xFF000000), P);
    theme.SetColor("switch.thumb.disabled", Color::Hex(0xFF7A7A7A), P);
    theme.SetColor("switch.border", Color::Hex(0xFF8A8A8A), P);
    theme.SetColor("switch.border.on", Color::Hex(0xFF60CDFF), P);

    theme.SetColor("slider.track", Color::Hex(0xFF3A3A3A), P);
    theme.SetColor("slider.track.hover", Color::Hex(0xFF444444), P);
    theme.SetColor("slider.fill", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("slider.fill.hover", Color::Hex(0xFF4FC3F7), P);
    theme.SetColor("slider.fill.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("slider.thumb", Color::Hex(0xFFE8E8E8), P);
    theme.SetColor("slider.thumb.hover", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("slider.thumb.border", Color::Hex(0xFF1C1C1C), P);

    // ---- Input / Search / Spin / Field ----
    theme.SetColor("input.bg", Color::Hex(0xFF1F1F1F), P);
    theme.SetColor("input.bg.hover", Color::Hex(0xFF262626), P);
    theme.SetColor("input.bg.focus", Color::Hex(0xFF1F1F1F), P);
    theme.SetColor("input.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("input.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("input.stroke.hover", Color::Hex(0xFF5A5A5A), P);
    theme.SetColor("input.stroke.focus", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("input.stroke.disabled", Color::Hex(0xFF2E2E2E), P);
    theme.SetColor("input.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("input.fg.placeholder", Color::Hex(0xFF8A8A8A), P);
    theme.SetColor("input.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("input.accent", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("input.sel", Color::Hex(0x4D60CDFF), P);
    theme.SetColor("input.caret", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("search.icon", Color::Hex(0xFFB0B0B0), P);
    theme.SetColor("search.clear", Color::Hex(0xFFB0B0B0), P);
    theme.SetColor("spin.button", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("spin.button.hover", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("field.label", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("field.helper", Color::Hex(0xFF8A8A8A), P);
    theme.SetColor("field.error", Color::Hex(0xFFFF99A4), P);

    // ---- SplitButton / NumberBox / Suggest ----
    theme.SetColor("splitbutton.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("splitbutton.bg.hover", Color::Hex(0xFF323232), P);
    theme.SetColor("splitbutton.bg.pressed", Color::Hex(0xFF232323), P);
    theme.SetColor("splitbutton.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("splitbutton.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("splitbutton.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("splitbutton.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("splitbutton.stroke.hover", Color::Hex(0xFF4A4A4A), P);
    theme.SetColor("splitbutton.focusRing", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("numberbox.button", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("numberbox.button.hover", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("suggest.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("suggest.stroke", Color::Hex(0xFF3A3A3A), P);
    theme.SetColor("suggest.item.hover", Color::Hex(0x14FFFFFF), P);
    theme.SetColor("suggest.fg", Color::Hex(0xFFFFFFFF), P);

    // ---- 窗口壳 ----
    theme.SetColor("shell.bg", Color::Hex(0xFF202020), P);
    theme.SetColor("shell.card", Color::Hex(0xFF272727), P);
    theme.SetColor("shell.card.stroke", Color::Hex(0x0FFFFFFF), P);

    // ---- 导航 ----
    theme.SetColor("nav.bg", Color::Hex(0x00000000), P);
    theme.SetColor("nav.item.hover", Color::Hex(0x08FFFFFF), P);
    theme.SetColor("nav.item.selected", Color::Hex(0x0FFFFFFF), P);
    theme.SetColor("nav.item.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("nav.item.fg.selected", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("nav.accent", Color::Hex(0xFF60CDFF), P);

    // ---- 浮层 / 菜单 / 下拉 / 提示 ----
    theme.SetColor("popup.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("popup.stroke", Color::Hex(0x1FFFFFFF), P);
    theme.SetColor("menu.item.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("menu.item.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("menu.item.hover", Color::Hex(0x14FFFFFF), P);
    theme.SetColor("menu.check.fg", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("menu.danger.fg", Color::Hex(0xFFFF99A4), P);
    theme.SetColor("menu.sep", Color::Hex(0x1FFFFFFF), P);

    theme.SetColor("combo.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("combo.bg.hover", Color::Hex(0xFF323232), P);
    theme.SetColor("combo.bg.pressed", Color::Hex(0xFF232323), P);
    theme.SetColor("combo.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("combo.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("combo.fg.placeholder", Color::Hex(0xFF8A8A8A), P);
    theme.SetColor("combo.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("combo.stroke.hover", Color::Hex(0xFF5A5A5A), P);
    theme.SetColor("combo.focusRing", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("bar.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("bar.fg.sub", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("bar.close.fg", Color::Hex(0xFFB0B0B0), P);
    theme.SetColor("bar.action.fg", Color::Hex(0xFF60CDFF), P);
    // 深色下消息条是"压低明度 + 保住语义色"，不是把浅色底直接反相
    theme.SetColor("bar.info.bg", Color::Hex(0xFF17293A), P);
    theme.SetColor("bar.info.accent", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("bar.success.bg", Color::Hex(0xFF12291A), P);
    theme.SetColor("bar.success.accent", Color::Hex(0xFF6CCB5F), P);
    theme.SetColor("bar.warning.bg", Color::Hex(0xFF2E2415), P);
    theme.SetColor("bar.warning.accent", Color::Hex(0xFFFCE100), P);
    theme.SetColor("bar.error.bg", Color::Hex(0xFF2C1618), P);
    theme.SetColor("bar.error.accent", Color::Hex(0xFFFF99A4), P);

    theme.SetColor("tooltip.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("tooltip.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("tooltip.stroke", Color::Hex(0xFF3D3D3D), P);

    theme.SetColor("dialog.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("dialog.title.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("dialog.text.fg", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("dialog.scrim", Color::Hex(0x66000000), P);
    theme.SetColor("dialog.primary.bg", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("dialog.primary.bg.hover", Color::Hex(0xFF4FC3F7), P);
    theme.SetColor("dialog.primary.fg", Color::Hex(0xFF000000), P);
    theme.SetColor("dialog.close.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("dialog.close.bg.hover", Color::Hex(0xFF383838), P);
    theme.SetColor("dialog.close.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("dialog.close.stroke", Color::Hex(0xFF3D3D3D), P);

    // 细项（浅色段里那批）
    theme.SetColor("combo.chevron", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("combo.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("input.icon", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("input.icon.hover", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("numberbox.button.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("bar.close.fg.hover", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("timepicker.stroke.disabled", Color::Hex(0xFF2E2E2E), P);
    theme.SetColor("timepicker.icon", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("datepicker.stroke.disabled", Color::Hex(0xFF2E2E2E), P);
    theme.SetColor("datepicker.icon", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("splitbutton.stroke.disabled", Color::Hex(0xFF2E2E2E), P);

    // 选择器家族
    theme.SetColor("flyout.bg", Color::Hex(0xFF2B2B2B), P);
    theme.SetColor("flyout.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("flyout.row.hover", Color::Hex(0x14FFFFFF), P);
    theme.SetColor("flyout.row.selected", Color::Hex(0x2960CDFF), P);
    theme.SetColor("flyout.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("flyout.fg.muted", Color::Hex(0xFF8A8A8A), P);

    theme.SetColor("timepicker.bg", Color::Hex(0xFF1F1F1F), P);
    theme.SetColor("timepicker.bg.hover", Color::Hex(0xFF262626), P);
    theme.SetColor("timepicker.bg.pressed", Color::Hex(0xFF1A1A1A), P);
    theme.SetColor("timepicker.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("timepicker.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("timepicker.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("timepicker.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("timepicker.stroke.hover", Color::Hex(0xFF5A5A5A), P);
    theme.SetColor("timepicker.focus", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("datepicker.bg", Color::Hex(0xFF1F1F1F), P);
    theme.SetColor("datepicker.bg.hover", Color::Hex(0xFF262626), P);
    theme.SetColor("datepicker.bg.pressed", Color::Hex(0xFF1A1A1A), P);
    theme.SetColor("datepicker.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("datepicker.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("datepicker.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("datepicker.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("datepicker.stroke.hover", Color::Hex(0xFF5A5A5A), P);
    theme.SetColor("datepicker.focus", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("colorpicker.bg", Color::Hex(0xFF1F1F1F), P);
    theme.SetColor("colorpicker.bg.hover", Color::Hex(0xFF262626), P);
    theme.SetColor("colorpicker.bg.pressed", Color::Hex(0xFF1A1A1A), P);
    theme.SetColor("colorpicker.bg.disabled", Color::Hex(0xFF242424), P);
    theme.SetColor("colorpicker.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("colorpicker.fg.disabled", Color::Hex(0xFF5C5C5C), P);
    theme.SetColor("colorpicker.stroke", Color::Hex(0xFF3D3D3D), P);
    theme.SetColor("colorpicker.stroke.hover", Color::Hex(0xFF5A5A5A), P);
    theme.SetColor("colorpicker.focus", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("colorpicker.stroke.disabled", Color::Hex(0xFF2E2E2E), P);

    // ---- TitleBar / Pager (窗口壳与分页) ----
    theme.SetColor("titlebar.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("titlebar.sub.fg", Color::Hex(0xFFB4B4B4), P);
    theme.SetColor("titlebar.button.hover", Color::Hex(0x17FFFFFF), P);
    theme.SetColor("titlebar.button.press", Color::Hex(0x0FFFFFFF), P);
    theme.SetColor("titlebar.close.hover", Color::Hex(0xFFC42B1C), P);
    theme.SetColor("titlebar.close.press", Color::Hex(0xFFB22A1E), P);
    theme.SetColor("titlebar.close.fg", Color::Hex(0xFFFFFFFF), P);

    theme.SetColor("pager.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("pager.fg.current", Color::Hex(0xFF000000), P);
    theme.SetColor("pager.bg.current", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("pager.bg.hover", Color::Hex(0x17FFFFFF), P);
    theme.SetColor("pager.bg.press", Color::Hex(0x0FFFFFFF), P);
    theme.SetColor("pager.fg.ellipsis", Color::Hex(0xFF9A9A9A), P);
    theme.SetColor("pager.fg.disabled", Color::Hex(0xFF5C5C5C), P);

    theme.SetColor("pips.dot.rest", Color::Hex(0x33FFFFFF), P);
    theme.SetColor("pips.dot.active", Color::Hex(0xFF60CDFF), P);
    theme.SetColor("pips.dot.hover", Color::Hex(0x66FFFFFF), P);
    theme.SetColor("pips.arrow.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("pips.fg.disabled", Color::Hex(0xFF5C5C5C), P);

    // ---- MenuBar / TabView ----
    theme.SetColor("menubar.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("menubar.fg.open", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("menubar.bg.hover", Color::Hex(0x17FFFFFF), P);
    theme.SetColor("menubar.bg.press", Color::Hex(0x0FFFFFFF), P);
    theme.SetColor("menubar.bg.open", Color::Hex(0x17FFFFFF), P);

    theme.SetColor("tabview.fg", Color::Hex(0xFFC7C7C7), P);
    theme.SetColor("tabview.fg.selected", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("tabview.bg.hover", Color::Hex(0x0FFFFFFF), P);
    theme.SetColor("tabview.bg.press", Color::Hex(0x08FFFFFF), P);
    theme.SetColor("tabview.bg.selected", Color::Hex(0xFF2D2D2D), P);
    theme.SetColor("tabview.header.bg", Color::Hex(0xFF202020), P);
    theme.SetColor("tabview.separator", Color::Hex(0x15FFFFFF), P);
    theme.SetColor("tabview.close.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("tabview.close.bg.hover", Color::Hex(0x0FFFFFFF), P);
    theme.SetColor("tabview.add.fg", Color::Hex(0xFFFFFFFF), P);
    theme.SetColor("tabview.stroke", Color::Hex(0xFF2C2C2C), P);
}


} // namespace xgui
