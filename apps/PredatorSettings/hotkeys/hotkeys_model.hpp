#pragma once
#include "predator/power/profile_cycle.hpp"
#include "predator/protocol/osd_protocol.hpp"
#include "predator/power/profile_reference.hpp"
#include "predator/protocol/power_protocol.hpp"
#include <cwchar>
#include <string>
#include <string_view>
#include <stdexcept>

namespace hotkeys_model {
namespace layout {
inline constexpr int card_height = 96, card_extra = card_height - 63;
}

// Experimental references only. USB-C PD shares battery references as requested; unknown GPU stays absent.
struct PowerCard {
    std::optional<unsigned> pl1, pl2;
    std::optional<double> gpu_min, gpu_max;
};

inline constexpr PowerCard power_card(predator::Profile p, predator::PowerSource source) noexcept {
    using predator::PowerSource;
    using predator::Profile;
    if (source == PowerSource::AC) {
        if (auto r = predator::profile_reference(p))
            return {r->pl1_dynamic_w, r->pl2_dynamic_w, r->gpu_min_w(), r->gpu_max_w()};
    } else if (source == PowerSource::Battery || source == PowerSource::UsbPd) {
        if (p == Profile::Eco)
            return {55u, 50u, {}, {}};
        if (p == Profile::Balanced)
            return {80u, 160u, {}, {}};
    }
    return {};
}

struct Preferences {
    unsigned profiles = predator::all_profiles_mask;
    unsigned eco_threshold = predator::default_eco_threshold;
    bool turbo_oc = false; // Overclock GPU en Turbo
    unsigned ac_profile = 0;      // 0 keeps the current one; otherwise tile index + 1 (never Turbo).
    unsigned battery_profile = 0; // Only Eco, Silencioso or Equilibrado (1 to 3).
};

constexpr bool valid(Preferences p) noexcept {
    return predator::valid_profile_mask(p.profiles) && predator::valid_eco_threshold(p.eco_threshold) &&
           p.ac_profile <= 4 && p.battery_profile <= 3;
}

std::string encode(Preferences p);

Preferences decode(std::string_view content);

inline constexpr const wchar_t *names[] = {L"Eco", L"Silencioso", L"Equilibrado", L"Rendimiento", L"Turbo"};

constexpr predator::Profile from_tile(unsigned i) noexcept {
    return static_cast<predator::Profile>(4 - i);
}
}
