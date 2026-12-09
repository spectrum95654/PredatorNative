#pragma once
#include "predator/memory_reference.hpp"
#include <windows.h>
#include <pdh.h>
#include <optional>
#include <array>
#include <cstdint>
namespace predator {struct Memory{uint64_t total,available;};Memory memory();struct CpuSample{std::optional<double> time,performance,frequency,utility;};class CpuCounters{PDH_HQUERY q_=nullptr;std::array<PDH_HCOUNTER,4> counters_{};public:CpuCounters();~CpuCounters();CpuCounters(const CpuCounters&)=delete;CpuCounters& operator=(const CpuCounters&)=delete;CpuSample sample();};}

#include <string>
#include <vector>
namespace predator {struct MemoryModule {std::wstring locator,manufacturer,part;uint64_t capacity;std::optional<uint64_t> configured_mt_s,voltage_mv;};std::vector<MemoryModule> memory_inventory();}
