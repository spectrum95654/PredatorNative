#pragma once
#include "predator/config_protocol.hpp"
#include <cstdint>
namespace predator {
// All five recognized profiles may request cooling; never change profile during a transaction.
inline constexpr bool fan_profile_stable(Profile initial,Profile current) noexcept {
 return static_cast<unsigned>(initial)<=static_cast<unsigned>(Profile::Eco)&&initial==current;
}
struct FansState{uint16_t behavior;uint16_t cpu_percent;uint16_t gpu_percent;};FansState read_fans();enum class FanMode{Auto,MaxBoth,MaxCpu,MaxGpu};void set_fans(FanMode mode);void set_manual_fans(ManualFan fan,unsigned cpu_percent,unsigned gpu_percent);}
