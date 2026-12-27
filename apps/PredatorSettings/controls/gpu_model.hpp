#pragma once
// Historical v0.4.2 WDDM instance parser and busiest-engine aggregation,
// adapted to direct PDH counters rather than the WMI formatted provider.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <regex>
#include <string>
#include <stdexcept>
#include <utility>
#include <tuple>
#include <vector>

namespace gpu_telemetry {
struct EngineKey {
    uint32_t high, low, phys, engine;
};

struct MemoryKey {
    uint32_t high, low, phys;
};

std::optional<EngineKey> parse_engine(const std::wstring &name);

std::optional<MemoryKey> parse_memory(const std::wstring &name);

std::optional<unsigned> busiest(const std::vector<std::pair<EngineKey, double>> &rows, uint32_t high,
                                       uint32_t low);

std::optional<unsigned> memory_percent(uint64_t used, uint64_t total) noexcept;

std::optional<unsigned> temperature_tenths(unsigned raw, bool powered) noexcept;
}
