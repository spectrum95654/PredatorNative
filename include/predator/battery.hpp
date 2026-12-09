#pragma once
#include <array>
#include <cstdint>
namespace predator {struct BatteryLimit { unsigned functions; std::array<uint8_t,5> status; bool limited() const {return status[0]==1;} };BatteryLimit read_battery_limit();void set_battery_limit(bool enabled);}

#include <optional>
namespace predator {struct BatteryHealth {std::optional<uint64_t> designed_mwh,full_mwh;std::optional<double> health_percent;};BatteryHealth read_battery_health();}
