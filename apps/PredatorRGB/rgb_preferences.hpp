#pragma once
#include "predator/config.hpp"
#include <array>
namespace rgb {
using namespace predator;
struct Zone { bool enabled=false; LedSettings light; };
using Zones=std::array<Zone,6>;
Zones empty_zones();
Zones expand(const HardwarePreferences&);
HardwarePreferences collect(const Zones&,std::optional<unsigned> timeout);
void validate_rgb(const HardwarePreferences&);
}
