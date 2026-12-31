#pragma once
// Modos de un clic. Cada campo vale 0 (no cambiar) o la opción elegida.
#include <array>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>

namespace modes_model {
enum Field : unsigned { Profile, Cooling, Cpu, Lights, Hz, fields };
inline constexpr unsigned count = 3, hz_max = 1;
inline constexpr const wchar_t *names[count] = {L"Juego", L"Trabajo", L"Noche"};
// Perfil: 1 Eco … 5 Turbo. Refrigeración: 1 Automático, 2 Máximo, 3 Personalizado, 4 Térmico.
// CPU: plan + 1. Luces: 1 encendidas, 2 apagadas. Hz: 1 máxima o el valor en Hz.
using Mode = std::array<unsigned, fields>;
using Modes = std::array<Mode, count>;
inline constexpr Modes defaults{{{4, 4, 6, 1, hz_max}, {3, 1, 5, 0, 0}, {2, 1, 4, 2, 60}}};

constexpr bool valid(unsigned field, unsigned v) noexcept {
    constexpr unsigned top[fields] = {5, 4, 9, 2, 1000};
    return field < fields && v <= top[field];
}

// Estado leído del equipo; sin valor = desconocido. Los Hz no se comparan.
using State = std::array<std::optional<unsigned>, Hz>;

constexpr bool matches(const Mode &mode, const State &state) noexcept {
    bool any = false;
    for (unsigned f = 0; f < Hz; ++f) {
        if (!mode[f])
            continue;
        if (!state[f] || *state[f] != mode[f])
            return false;
        any = true;
    }
    return any;
}

inline std::string encode(const Modes &modes) {
    std::string out;
    for (unsigned m = 0; m < count; ++m) {
        out += "Mode" + std::to_string(m + 1) + "=";
        for (unsigned f = 0; f < fields; ++f)
            out += (f ? "," : "") + std::to_string(modes[m][f]);
        out += '\n';
    }
    return out;
}

// Una línea dañada se ignora y ese modo conserva su valor.
inline void decode_line(Modes &modes, std::string_view line) noexcept {
    if (line.size() < 7 || line.substr(0, 4) != "Mode" || line[5] != '=')
        return;
    const unsigned m = static_cast<unsigned>(line[4] - '1');
    if (m >= count)
        return;
    Mode next{};
    const char *p = line.data() + 6, *end = line.data() + line.size();
    for (unsigned f = 0; f < fields; ++f) {
        if (f && (p == end || *p++ != ','))
            return;
        const auto r = std::from_chars(p, end, next[f]);
        if (r.ec != std::errc{} || !valid(f, next[f]))
            return;
        p = r.ptr;
    }
    if (p == end)
        modes[m] = next;
}
} // namespace modes_model
