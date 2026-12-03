// Copyright 2026 XGstudio
// SPDX-License-Identifier: Apache-2.0

#pragma once

// 默认静态链接；构建 DLL 时定义 XGUI_DLL（库本体自动带 XGUI_EXPORTS）。
#if defined(XGUI_DLL) && defined(_WIN32)
#  ifdef XGUI_EXPORTS
#    define XGUI_API __declspec(dllexport)
#  else
#    define XGUI_API __declspec(dllimport)
#  endif
#else
#  define XGUI_API
#endif
