#pragma once
#include <array>
#include <cstdint>
namespace predator {struct BatteryLimit { unsigned functions; std::array<uint8_t,5> status; bool limited() const {return status[0]==1;} };BatteryLimit read_battery_limit();void set_battery_limit(bool enabled);}

#include <optional>
#include <string>
#include <string_view>
#include <limits>
namespace predator {
// Validate the Gregorian calendar date; absent or nonsensical driver data stays unknown.
inline std::wstring battery_manufacture_date(unsigned year,unsigned month,unsigned day){
 if(year<1900||year>2100||month<1||month>12||day<1)return {};
 constexpr unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
 const bool leap=year%4==0&&(year%100!=0||year%400==0);
 if(day>days[month-1]+(month==2&&leap?1u:0u))return {};
 auto two=[](unsigned v){return std::wstring(v<10?L"0":L"")+std::to_wstring(v);};
 return std::to_wstring(year)+L"-"+two(month)+L"-"+two(day);
}
inline std::wstring battery_manufacture_date_wmi(std::wstring_view raw){
 // CIM_DATETIME: YYYYMMDDhhmmss.mmmmmmsUUU. Preserve the date, not the time zone.
 if(raw.size()!=25||raw[14]!=L'.'||(raw[21]!=L'+'&&raw[21]!=L'-'))return {};
 for(unsigned i=0;i<8;++i)if(raw[i]<L'0'||raw[i]>L'9')return {};
 auto number=[raw](unsigned pos,unsigned count){unsigned v=0;for(unsigned i=0;i<count;++i)v=v*10+static_cast<unsigned>(raw[pos+i]-L'0');return v;};
 return battery_manufacture_date(number(0,4),number(4,2),number(6,2));
}
struct BatteryHealth {std::optional<uint64_t> designed_mwh,full_mwh;std::optional<double> health_percent;std::wstring manufacture_date;};BatteryHealth read_battery_health();}

namespace predator {
// The firmware advertises functions by bit and returns one status byte per bit.
// Unknown status values must never be interpreted as inactive.
enum class CalibrationStatus { Unknown, Unsupported, Inactive, Active };
constexpr CalibrationStatus battery_calibration_status(const BatteryLimit& b) noexcept {
 if(!(b.functions&2u))return CalibrationStatus::Unsupported;
 return b.status[1]==0?CalibrationStatus::Inactive:b.status[1]==1?CalibrationStatus::Active:CalibrationStatus::Unknown;
}
constexpr bool calibration_start_allowed(const BatteryLimit& b,bool ac,unsigned percent) noexcept {
 return battery_calibration_status(b)==CalibrationStatus::Inactive&&b.status[0]==0&&ac&&percent>=50&&percent<=100;
}
constexpr bool calibration_cancel_allowed(const BatteryLimit& b) noexcept {return battery_calibration_status(b)==CalibrationStatus::Active;}
void set_battery_calibration(bool enabled);
enum class BatteryFlow { Idle, Charging, Discharging };
struct BatteryTelemetry {
 std::optional<uint32_t> cycles;std::optional<double> temperature_c;
 std::optional<uint32_t> designed_mwh,full_mwh,remaining_mwh,voltage_mv;
 std::optional<int32_t> rate_mw;std::optional<BatteryFlow> flow;std::optional<bool> ac_online;
 std::wstring manufacturer,manufacture_date;
};
inline std::optional<uint32_t> battery_capacity(uint32_t raw,bool absolute) noexcept {
 if(!absolute||raw==0xffffffffu)return std::nullopt;return raw;
}
inline std::optional<uint32_t> battery_voltage(uint32_t raw) noexcept {
 if(!raw||raw==0xffffffffu)return std::nullopt;return raw;
}
inline std::optional<int32_t> battery_rate(int32_t raw,bool absolute) noexcept {
 if(!absolute||raw==(std::numeric_limits<int32_t>::min)())return std::nullopt;return raw;
}
inline std::optional<double> battery_current_a(const BatteryTelemetry& b) noexcept {
 if(!b.rate_mw||!b.voltage_mv||!*b.voltage_mv)return std::nullopt;
 return static_cast<double>(*b.rate_mw)/static_cast<double>(*b.voltage_mv);
}
inline std::optional<double> battery_charge_percent(const BatteryTelemetry& b) noexcept {
 if(!b.remaining_mwh||!b.full_mwh||!*b.full_mwh||*b.remaining_mwh>*b.full_mwh)return std::nullopt;
 return 100.0*static_cast<double>(*b.remaining_mwh)/static_cast<double>(*b.full_mwh);
}
BatteryTelemetry read_battery_telemetry();
inline std::optional<uint32_t> battery_cycle_count(uint32_t raw) noexcept {
 if(raw==0||raw==0xffffffffu)return std::nullopt;
 return raw;
}
inline std::optional<double> battery_temperature_c(uint64_t raw) noexcept {
 if(raw<1732u||raw>3732u)return std::nullopt;
 return static_cast<double>(raw)/10.0-273.15;
}
inline std::optional<double> acer_battery_temperature_c(std::optional<bool> success,uint64_t raw) noexcept {
 // Some COM/DCOM WMI providers omit ReturnValue after a successful ExecMethod.
 if(success.has_value()&&!*success)return std::nullopt;
 return battery_temperature_c(raw);
}
}
