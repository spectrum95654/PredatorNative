#pragma once
#include <windows.h>
#include <optional>
#include "predator/lighting_protocol.hpp"

namespace color_picker {
// Modal, local preview only; nullopt means Cancel. Throws on creation failure.
std::optional<predator::LedColor> choose(HWND owner, predator::LedColor initial);
}
