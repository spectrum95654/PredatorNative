#pragma once
#include "predator/protocol/lighting_protocol.hpp"
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rgb {
using namespace predator;
inline constexpr std::array<LedEffect, 9> effects{LedEffect::Direct, LedEffect::Static, LedEffect::Breathing,
                                                  LedEffect::Neon,   LedEffect::Wave,   LedEffect::Shifting,
                                                  LedEffect::Zoom,   LedEffect::Meteor, LedEffect::Twinkling};
// Mismo orden que effects.
inline constexpr const wchar_t *effect_names[] = {L"Directo", L"Estático", L"Respiración",
                                                  L"Neón",    L"Onda",     L"Desplazamiento",
                                                  L"Zoom",    L"Meteoro",  L"Destellos"};

constexpr bool has_direction(LedEffect e) noexcept {
    return e == LedEffect::Wave;
}

constexpr bool has_speed(LedEffect e) noexcept {
    return e != LedEffect::Direct && e != LedEffect::Static && e != LedEffect::OperatingMode;
}

constexpr unsigned speed_max(LedTarget t) noexcept {
    return t == LedTarget::Keyboard ? 9u : 5u;
}

constexpr bool same_color(LedColor a, LedColor b) noexcept {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

constexpr size_t target_index(LedTarget t) noexcept {
    return t == LedTarget::Keyboard ? 0u : t == LedTarget::Button ? 1u : 2u;
}

constexpr LedTarget target_at(size_t i) noexcept {
    return i == 0 ? LedTarget::Keyboard : i == 1 ? LedTarget::Button : LedTarget::Lid;
}

constexpr unsigned color_count(LedTarget t, LedEffect e) noexcept {
    return (e == LedEffect::Direct || e == LedEffect::Static)      ? (t == LedTarget::Keyboard ? 4u : 1u)
           : (t == LedTarget::Button && e == LedEffect::Breathing) ? 1u
                                                                   : 0u;
}

size_t mode_index(LedEffect);

struct Mode {
    LedEffect effect = LedEffect::Direct;
    unsigned brightness = 50, speed = 0, direction = 0;
    std::array<LedColor, 4> colors{};
};

struct Device {
    std::optional<LedEffect> active;
    std::array<std::optional<Mode>, effects.size()> modes;
};

struct Preferences {
    std::array<Device, 3> devices;
    bool muted = false;
};

Mode default_mode(LedTarget, LedEffect);
std::vector<LedSettings> reports(LedTarget, const Mode &);
std::vector<LedSettings> active_reports(const Preferences &);
bool complete(const Preferences &) noexcept;
Preferences default_preferences();
Mode remembered(const Preferences &, LedTarget, LedEffect);
void remember(Preferences &, LedTarget, const Mode &, bool activate);
std::optional<LedColor> parse_hex_color(std::wstring_view) noexcept;
std::optional<unsigned> parse_slider_value(std::wstring_view, unsigned, unsigned) noexcept;
std::string encode(const Preferences &);
Preferences decode(std::string_view s, bool recover = false);
bool preferences_changed(const Preferences &, const Preferences &);
bool same_target(const Preferences &, LedTarget, const Mode &);
}
