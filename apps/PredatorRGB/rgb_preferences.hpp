#pragma once
#include "predator/config.hpp"
#include <array>
namespace rgb {
using namespace predator;
struct Zone { bool enabled=false; LedSettings light; };
using Zones=std::array<Zone,6>;
constexpr bool has_direction(LedEffect effect) noexcept { return effect==LedEffect::Wave; }
constexpr unsigned button_brightness(LedEffect effect) noexcept {return effect==LedEffect::OperatingMode?0u:100u;}
Zones empty_zones();
Zones expand(const HardwarePreferences&);
HardwarePreferences collect(const Zones&,std::optional<unsigned> timeout);
HardwarePreferences canonical_rgb(const HardwarePreferences&);
void validate_rgb(const HardwarePreferences&);
}
