// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0
//
// Input：单行文本编辑框。自带选区、光标、水平滚动、剪贴板、快捷键，
// 以及 IME 组字串的落位（组字串内容由宿主从 WM_IME_COMPOSITION 喂进来）。
//
// 不接管消息循环：宿主把 WM_CHAR / WM_KEYDOWN / WM_IME_* 转发进来即可。

#pragma once

#include "xgui/Control.h"
#include "xgui/Renderer.h"

#include <functional>
#include <string>

namespace xgui {

class Input : public Control {
public:
    explicit Input(const char* name = "input");

    // ---- 内容 ----
    void SetText(const std::wstring& t);       // 外部赋值，光标落到末尾
    const std::wstring& Text() const { return text_; }
    void SetPlaceholder(const std::wstring& p) { placeholder_ = p; }
    void SetMaxLength(int n) { maxLen_ = n; }
    void SetPassword(bool on) { password_ = on; }
    bool Password() const { return password_; }

    // ---- 回调 ----
    void SetOnChange(std::function<void(const std::wstring&)> cb) { onChange_ = std::move(cb); }
    void SetOnSubmit(std::function<void(const std::wstring&)> cb) { onSubmit_ = std::move(cb); }
    // 回车/失焦时告诉宿主"编辑完了"，宿主可在此提交校验
    void SetOnCommit(std::function<void(const std::wstring&)> cb) { onCommit_ = std::move(cb); }

    // ---- 选区 / 光标 ----
    bool HasSelection() const { return anchor_ != caret_; }
    int SelStart() const { return (std::min)(anchor_, caret_); }
    int SelEnd() const { return (std::max)(anchor_, caret_); }
    int Caret() const { return caret_; }
    void SelectAll();
    void SetCaret(int index, bool extend = false);
    // 光标在客户区里的矩形（宿主用它给 IME 定位候选窗）
    Rect CaretRect() const { return caretRect_; }

    // ---- IME ----
    // 传空串表示组字结束。组字期间不写进 text_，等 WM_CHAR 提交。
    void SetComposition(const std::wstring& s);
    bool Composing() const { return !composition_.empty(); }
    // 宿主拿到 GCS_RESULTSTR 后调这个提交，不做选区删除以外的事
    void CommitText(const std::wstring& s);

    // ---- 交互 ----
    bool Interactive() const override { return !HasState(ControlState::Disabled); }
    int CursorKind() const override { return 2; }
    void OnPointerDown(const Point& p) override;
    void OnPointerUp(const Point& p) override;
    void OnPointerMove(const Point& p) override;
    void OnKeyDown(int vk) override;
    void OnChar(wchar_t ch) override;
    void OnActivate() override { SetStateBit(ControlState::Focused, true); }
    bool Tick(float dt) override;

    Size Measure(const Size& available, Renderer* renderer) override;
    void Paint(Renderer& renderer, DrawList& dl, const StyleSnapshot& style) override;
    Rect DamageBounds(const Renderer& renderer) const override;
    void OnStyleChanged() override;

protected:
    // 子类（Search / Spin）可以在文本区两侧挂装饰，不改变编辑行为
    virtual float LeadingPad() const { return 0.f; }
    virtual float TrailingPad() const { return 0.f; }

    // ---- 编辑原语（子类也可直接用）----
    void InsertText(const std::wstring& s);
    bool DeleteSelection();
    void DeleteBackward(bool byWord);
    void DeleteForward(bool byWord);
    void MoveCaretBy(int delta, bool extend, bool byWord);
    void CopyToClipboard(bool cut);
    void PasteFromClipboard();

    uint32_t EnsureLayout(Renderer& renderer);
    float CaretLocalX(Renderer& renderer) const;   // 相对文本起点
    Rect TextArea() const { return textArea_; }
    void UpdateTextArea();
    void ScrollToCaret(Renderer& renderer);
    void NotifyChange();
    std::wstring DisplayText() const;

    std::wstring text_;
    std::wstring placeholder_;
    std::wstring composition_;
    // 聚焦进度：底色/描边淡入 + 底部 accent 线从中心展开
    Motion focusM_;
    int anchor_ = 0;
    int caret_ = 0;
    int maxLen_ = 0;
    bool password_ = false;

    float blinkT_ = 0.f;
    bool blinkOn_ = true;
    float scrollX_ = 0.f;

    // 双击 / 三击
    uint64_t lastClickMs_ = 0;
    Point lastClickPos_;
    int clickCount_ = 0;
    bool dragging_ = false;
    // 拖选阈值：按下后手抖 2px 不算拖选，否则每次点击都糊出一块选区
    Point dragStartPos_;
    int dragStartIdx_ = 0;
    bool dragArmed_ = false;

    Rect textArea_;
    Rect caretRect_;
    uint32_t handle_ = 0xFFFFFFFFu;
    std::wstring handleText_;
    float handleWidth_ = 0.f;
    Renderer* renderer_ = nullptr;

    std::function<void(const std::wstring&)> onChange_;
    std::function<void(const std::wstring&)> onSubmit_;
    std::function<void(const std::wstring&)> onCommit_;

    // 样式
    Color bg_, bgHover_, bgFocus_, bgDisabled_;
    Color stroke_, strokeHover_, strokeFocus_, strokeDisabled_;
    Color fg_, fgPlaceholder_, fgDisabled_;
    Color accent_, selColor_, caretColor_;
    float padX_ = 10.f, padY_ = 0.f, radius_ = 4.f, lineH_ = 20.f, fontSize_ = 14.f;
    float underlineW_ = 2.f;
    std::wstring family_;
};

} // namespace xgui
