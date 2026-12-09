#pragma once
#include "predator/protocol.hpp"
namespace predator {
enum class PowerSource { BatteryOrUnrecognized, ConventionalAc, UsbPd, Unknown };
Report ac_status_request();
std::optional<uint8_t> parse_ac_status(const Report&);
PowerSource decode_ac_status(uint8_t);
const wchar_t* power_source_name(PowerSource);
}
