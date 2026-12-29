#pragma once
#include <windows.h>
#include <string>

// Floating Bluetooth panel: battery of paired devices and pairing of new ones.
namespace bluetooth_popup {
// Connected classic devices with their battery level; empty when there is none.
std::wstring summary();
void show(HWND anchor, HFONT font);
}
