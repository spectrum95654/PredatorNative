#pragma once
#include "predator/config_protocol.hpp"
#include <cstdint>
namespace predator {struct FansState{uint16_t behavior;uint16_t cpu_percent;uint16_t gpu_percent;};FansState read_fans();enum class FanMode{Auto,MaxBoth,MaxCpu,MaxGpu};void set_fans(FanMode mode);void set_manual_fans(ManualFan fan,unsigned cpu_percent,unsigned gpu_percent);}
