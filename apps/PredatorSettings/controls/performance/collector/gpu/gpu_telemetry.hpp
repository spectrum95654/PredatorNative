#pragma once
#include <optional>
#include <memory>
#include <cstdint>

namespace gpu_telemetry {
// GPU integrada (Intel o AMD): mismos contadores, sin sensor de temperatura propio.
struct Integrated {
    std::optional<unsigned> utilization, three_d, decode, encode;
    std::optional<uint64_t> shared_used, shared_total;
};
struct Sample {
    std::optional<Integrated> integrated;
    std::optional<unsigned> temperature, utilization, three_d, decode, encode;
    std::optional<uint64_t> used, total, shared_used, shared_total;
    bool native_temperature_answered = false;
};

// Only on demand. No D3D device, no vendor runtime, no background query.
class Meter {
    struct Impl;
    std::unique_ptr<Impl> impl_;

public:
    Meter();
    ~Meter();
    Meter(const Meter &) = delete;
    Meter &operator=(const Meter &) = delete;
    Sample Read();
};

}
