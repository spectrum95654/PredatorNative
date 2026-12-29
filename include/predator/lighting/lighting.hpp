#pragma once
#include "predator/protocol/lighting_protocol.hpp"
#include <vector>

namespace predator {
// Preflight all reports and capabilities before writing; no A4 readback.
enum class LedAvailability { RequireAll, SkipAbsent };
void set_lights(const std::vector<LedSettings> &, LedAvailability policy = LedAvailability::RequireAll);
}
