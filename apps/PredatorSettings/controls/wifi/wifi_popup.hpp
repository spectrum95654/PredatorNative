#pragma once
#include <windows.h>
#include <string>

namespace wifi_popup {
// "Network · 90 %" of the current connection; empty when there is none.
std::wstring summary();
void show(HWND anchor, HFONT font);
}
