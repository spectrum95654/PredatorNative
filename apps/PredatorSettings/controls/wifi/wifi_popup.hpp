#pragma once
#include <windows.h>
#include <string>

namespace wifi_popup {
// SSID and signal of the specified connected adapter; empty when it has no Wi-Fi link.
std::wstring link_summary(const GUID &adapter);
void show(HWND anchor, HFONT font);
}
