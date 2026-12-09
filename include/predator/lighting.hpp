#pragma once
#include "predator/lighting_protocol.hpp"
#include <vector>
namespace predator {
// A2 selects a target; A3 reads capabilities, not current RGB state.
std::array<LedCaps,3> lighting_capabilities();
// Firmware-driven effects. Explicit calls only; no animation worker or RGB flash on profile changes.
void set_light(const LedSettings&);
// Preflight all reports and capabilities before writing; no readback of RGB state.
void set_lights(const std::vector<LedSettings>&);
void set_static_light(LedTarget target,unsigned mask,unsigned brightness,LedColor color);
}
