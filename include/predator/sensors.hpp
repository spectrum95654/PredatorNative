#pragma once
#include <optional>
#include <cstdint>
namespace predator {struct Sensors{std::optional<uint16_t> cpu_c,gpu_c,cpu_rpm,gpu_rpm,auxiliary_c;};Sensors read_sensors(bool include_gpu_temperature=false,bool include_auxiliary=false);}
