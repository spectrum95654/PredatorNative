#pragma once
#include <optional>
#include <atomic>
#include <cstdint>
namespace predator {struct Sensors{std::optional<uint16_t> cpu_c,gpu_c,cpu_rpm,gpu_rpm,auxiliary_c;};// A cancelled monitoring pass must not issue additional sensor requests.
inline bool sensor_read_allowed(const std::atomic<bool>* active=nullptr) noexcept {return !active||active->load(std::memory_order_acquire);}
Sensors read_sensors(bool include_gpu_temperature=false,bool include_auxiliary=false,const std::atomic<bool>* active=nullptr);}
