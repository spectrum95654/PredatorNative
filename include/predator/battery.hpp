#pragma once
#include <array>
#include <cstdint>
namespace predator {struct BatteryLimit { unsigned functions; std::array<uint8_t,5> status; bool limited() const {return status[0]==1;} };BatteryLimit read_battery_limit();void set_battery_limit(bool enabled);}

#include <optional>
namespace predator {struct BatteryHealth {std::optional<uint64_t> designed_mwh,full_mwh;std::optional<double> health_percent;};BatteryHealth read_battery_health();}

namespace predator {
struct BatteryTelemetry {std::optional<uint32_t> cycles;std::optional<double> temperature_c;};
BatteryTelemetry read_battery_telemetry();
inline std::optional<uint32_t> battery_cycle_count(uint32_t raw) noexcept {
 if(raw==0||raw==0xffffffffu)return std::nullopt;
 return raw;
}
inline std::optional<double> battery_temperature_c(uint32_t raw) noexcept {
 if(raw<1732u||raw>3732u)return std::nullopt;
 return static_cast<double>(raw)/10.0-273.15;
}
}
