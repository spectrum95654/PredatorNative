#pragma once
#include "predator/lighting_protocol.hpp"
#include <vector>
#include <optional>
namespace predator {
// A2 selects a target; A3 reads capabilities, not current RGB state.
std::array<LedCaps,3> lighting_capabilities();
// Explicit diagnostic only: GET A4 is not a validated current-brightness protocol.
// A2 selects the target; no A4 SetFeature is sent. Null means query failed.
std::array<std::optional<LedReport>,3> probe_lighting_reports();
// Firmware-driven effects. Explicit calls only; no animation worker or RGB flash on profile changes.
void set_light(const LedSettings&);
// Preflight all reports and capabilities before writing; no readback of RGB state.
void set_lights(const std::vector<LedSettings>&);
void set_static_light(LedTarget target,unsigned mask,unsigned brightness,LedColor color);
}
