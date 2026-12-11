#pragma once
#include <windows.h>
#include <optional>
#include "predator/lighting_protocol.hpp"

namespace color_picker {
inline constexpr UINT completed_message=WM_APP+28;
HWND create(HWND owner,predator::LedColor initial);
bool reset(HWND panel,predator::LedColor initial) noexcept;
std::optional<predator::LedColor> value(HWND panel);
}
