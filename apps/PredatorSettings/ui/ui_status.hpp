#pragma once
#include <windows.h>

namespace ui_status {
inline constexpr UINT message = WM_APP + 27, context_message = WM_APP + 117;

void show(HWND h, const wchar_t *text);

void context(HWND h, const wchar_t *text);
}
