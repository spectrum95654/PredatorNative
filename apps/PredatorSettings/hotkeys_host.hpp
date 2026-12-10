#pragma once
#include <windows.h>
namespace hotkeys_host {
int run(HINSTANCE instance);
bool start() noexcept;
bool stop() noexcept;
void open_settings() noexcept;
}
