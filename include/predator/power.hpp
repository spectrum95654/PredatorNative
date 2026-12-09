#pragma once
#include "predator/power_protocol.hpp"
namespace predator {
struct PowerReading { PowerSource source; uint8_t raw, windows_ac, battery_percent, battery_flags; };
// A single query. No wattage inferred, no power settings written.
PowerReading read_power();
}
