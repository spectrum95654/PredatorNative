#pragma once
#include "predator/protocol.hpp"
namespace predator {
enum class PowerSource { BatteryOrUnrecognized, ConventionalAc, UsbPd, Unknown };
Report ac_status_request();
std::optional<uint8_t> parse_ac_status(const Report&);
PowerSource decode_ac_status(uint8_t);
// Only classify corroborated HID/Win32 states. HID 00 cannot distinguish
// physical disconnection from a PD adapter that the EC does not recognize.
constexpr PowerSource confirmed_power_source(uint8_t hid_ac,uint8_t windows_ac) noexcept {
 if(hid_ac==1&&windows_ac==1)return PowerSource::ConventionalAc;
 if(hid_ac==4&&windows_ac==1)return PowerSource::UsbPd;
 if(hid_ac==0&&windows_ac==0)return PowerSource::BatteryOrUnrecognized;
 return PowerSource::Unknown;
}
const wchar_t* power_source_name(PowerSource);
}
