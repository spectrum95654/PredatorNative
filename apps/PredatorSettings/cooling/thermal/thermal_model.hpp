#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace thermal_model {
struct Point {
    unsigned t, v;
};

using Curve = std::vector<Point>;
using Table = std::array<uint8_t, 71>;
inline constexpr std::array<unsigned, 16> intervals{1,   2,   5,   10,  15,  30,  60,  120,
                                                    180, 240, 300, 360, 420, 480, 540, 600};
inline constexpr std::array<unsigned, 4> quantizers{1, 2, 5, 10};
// Filtro de picos: segundos que debe sostenerse una subida (0 = apagado).
inline constexpr std::array<unsigned, 8> rise_delays{0, 2, 3, 5, 10, 15, 20, 30};
inline constexpr unsigned max_hysteresis = 10;
inline constexpr unsigned max_ramp = 10; // %/s; 0 = sin rampa

// Acerca la velocidad enviada a la pedida, como mucho `up` o `down` puntos por paso de 1 s.
inline constexpr unsigned ramp(unsigned current, unsigned goal, unsigned up, unsigned down) noexcept {
    if (goal > current)
        return up && goal - current > up ? current + up : goal;
    return down && current - goal > down ? current - down : goal;
}
inline constexpr std::array<const char *, 4> names{"Silencioso", "Equilibrado", "Gaming", "Intensivo"};

Curve default_curve();

struct Profile {
    std::string name;
    unsigned seconds = 5, quant = 2, hysteresis = 2;
    Curve cpu = default_curve(), gpu = default_curve();
    unsigned channels = 3;
    unsigned rise = 3;
    unsigned ramp_up = 10, ramp_down = 2;
};

struct Settings {
    unsigned selected = 0;
    std::array<Profile, 4> slots{};
    std::array<std::string, 4> archived{};

    Settings();
};

// No arbitrary temperature ceiling. Zero is missing telemetry, not a temperature.
inline constexpr uint64_t safety_period_ms = 1000;

inline constexpr bool valid_temperature(unsigned t) noexcept {
    return t > 0;
}

inline constexpr bool valid_channels(unsigned channels) noexcept {
    return channels <= 3;
}

// A missing temperature releases only its own selected channel.
inline constexpr unsigned available_channels(unsigned channels, unsigned cpu, unsigned gpu) noexcept {
    return channels & ((valid_temperature(cpu) ? 1u : 0u) | (valid_temperature(gpu) ? 2u : 0u));
}

struct Telemetry {
    unsigned cpu = 0, gpu = 0, system = 0, cpu_percent = 127, gpu_percent = 127;
};

inline constexpr uint64_t pack(Telemetry t) noexcept {
    return (uint64_t(t.cpu & 255u)) | (uint64_t(t.gpu & 255u) << 8) | (uint64_t(t.system & 255u) << 16) |
           (uint64_t(t.cpu_percent & 127u) << 24) | (uint64_t(t.gpu_percent & 127u) << 31);
}

inline constexpr Telemetry unpack(uint64_t v) noexcept {
    return {unsigned(v & 255), unsigned((v >> 8) & 255), unsigned((v >> 16) & 255), unsigned((v >> 24) & 127),
            unsigned((v >> 31) & 127)};
}

inline constexpr bool release_manual(unsigned previous, unsigned next) noexcept {
    return (previous & ~next) != 0;
}

inline constexpr bool write_due(unsigned desired, unsigned accepted, bool curve_due) noexcept {
    return desired != accepted && (desired > accepted || curve_due);
}

bool valid_name(std::string_view s);

bool valid_curve(const Curve &c);

bool valid(const Profile &p);

void move_point(Curve &c, size_t i, unsigned t, unsigned v);

unsigned interpolate(const Curve &c, unsigned t);

bool add_point(Curve &c, unsigned t, unsigned v);

bool remove_point(Curve &c, size_t i);

unsigned quantize(unsigned v, unsigned q);

Table compile(const Curve &c, unsigned q);

// Descending transitions must remain below the previous output even at T+h.
struct Control {
    Table table{};
    unsigned h = 2, last = 0;
    bool initialized = false;
    unsigned rise = 0;
    std::vector<unsigned> recent{}; // una lectura por segundo

    unsigned sample(unsigned t);
};

// Mantiene un canal manual cuando su sensor falla de forma breve.
unsigned number(std::string_view s);

std::string_view take(std::string_view &s, char sep);

std::string encode_curve(const Curve &c);

Curve decode_curve(std::string_view s, bool legacy);

Profile decode_profile(std::string_view s);

std::string encode_profile(const Profile &p);

std::string encode(const Settings &s);

Settings decode(std::string_view s);
}
