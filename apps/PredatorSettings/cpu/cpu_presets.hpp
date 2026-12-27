#pragma once
#include <array>
#include <string>
#include <string_view>
#include <charconv>
#include <stdexcept>

namespace cpu_presets {
using Values = std::array<unsigned, 26>;

inline constexpr bool dynamic(unsigned i) noexcept {
    return (i >= 8 && i < 12) || i == 12 || i == 14;
}

constexpr bool matches(const Values &a, const Values &b) noexcept {
    for (unsigned i = 0; i < a.size(); ++i)
        if (!dynamic(i) && a[i] != b[i])
            return false;
    return true;
}

inline constexpr Values reference{5, 5,  5, 5,   100, 100, 100, 100, 33, 33, 50, 50, 100,
                                  0, 10, 0, 100, 100, 100, 100, 2,   2,  5,  5,  5,  5};
inline constexpr std::array<Values, 7> presets{
    {reference,
     {5, 5, 5, 5, 60, 40, 50, 30, 100, 100, 100, 100, 10, 0, 10, 0, 100, 25, 100, 25, 0, 0, 4, 4, 4, 4},
     {0, 0, 0, 0, 80, 60, 70, 50, 80, 90, 90, 100, 10, 0, 10, 0, 100, 75, 100, 50, 0, 0, 4, 4, 4, 4},
     {5, 5, 5, 5, 100, 85, 90, 75, 50, 60, 60, 70, 25, 0, 10, 0, 100, 100, 100, 100, 3, 3, 4, 4, 5, 5},
     {5, 5, 5, 5, 100, 100, 100, 100, 33, 33, 50, 50, 32, 0, 10, 0, 100, 100, 100, 100, 4, 3, 5, 5, 5, 5},
     {5, 5, 5, 5, 100, 100, 100, 100, 15, 10, 25, 20, 100, 25, 32, 10, 100, 100, 100, 100, 2, 4, 5, 5, 2, 2},
     {5, 5, 5, 5, 100, 100, 100, 100, 0, 0, 0, 0, 100, 100, 100, 100, 100, 100, 100, 100, 2, 2, 2, 2, 2, 2}}};
inline constexpr const wchar_t *names[] = {L"Predeterminado de Windows",
                                           L"Powerbank",
                                           L"Ahorro máximo",
                                           L"Eficiencia",
                                           L"Equilibrado",
                                           L"Rendimiento",
                                           L"Máximo rendimiento",
                                           L"Personalizado 1",
                                           L"Personalizado 2"};

struct Settings {
    unsigned selected = 0;
    std::array<Values, 2> custom{reference, reference};
};

constexpr bool valid(const Values &v) {
    for (unsigned i = 0; i < 26; ++i)
        if (v[i] > (i < 20 ? 100u : i < 22 ? 6u : 5u))
            return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!v[4 + i] || v[i] > v[4 + i] || (!dynamic(12 + i) && v[12 + i] > v[16 + i]))
            return false;
    return true;
}

std::string serialize(const Values &v);

Values parse(std::string_view s);

// Save only the twenty owned fields; retain compatibility with old 26-value files.
std::string serialize_owned(const Values &v);

Values parse_owned(std::string_view s);

std::string encode(const Settings &s);
}
