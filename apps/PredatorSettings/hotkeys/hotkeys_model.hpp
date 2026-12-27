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
};

constexpr bool valid(Preferences p) noexcept {
    return predator::valid_profile_mask(p.profiles) && predator::valid_eco_threshold(p.eco_threshold);
}

inline std::string encode(Preferences p) {
    if (!valid(p))
        throw std::invalid_argument("Hotkeys preferences");
    return "profiles=" + std::to_string(p.profiles) + "\neco_threshold=" + std::to_string(p.eco_threshold) +
           "\n";
}

inline Preferences decode(std::string_view content) {
    auto end = content.find('\n');
    if (end == content.npos)
        throw std::runtime_error("Invalid Hotkeys settings");
    auto extra = content.substr(end + 1);
    content = content.substr(0, end + 1);
    if (content.size() < 10 || content.size() > 13 || content.substr(0, 9) != "profiles=" ||
        content.back() != '\n')
        throw std::runtime_error("Invalid Hotkeys settings");
    auto value = content.substr(9, content.size() - 10);
    if (value.empty() || value.size() > 2 || value.find_first_not_of("0123456789") != value.npos)
        throw std::runtime_error("Invalid profile mask");
    unsigned n = 0;
    for (char c : value)
        n = n * 10 + static_cast<unsigned>(c - '0');
    Preferences p{n};
    if (!extra.empty()) {
        constexpr std::string_view key = "eco_threshold=";
        if (extra.size() <= key.size() || extra.substr(0, key.size()) != key || extra.back() != '\n')
            throw std::runtime_error("Invalid Eco threshold");
        auto v = extra.substr(key.size(), extra.size() - key.size() - 1);
        if (v.empty() || v.size() > 3 || v.find_first_not_of("0123456789") != v.npos)
            throw std::runtime_error("Invalid Eco threshold");
        p.eco_threshold = 0;
        for (char c : v)
            p.eco_threshold = p.eco_threshold * 10 + static_cast<unsigned>(c - '0');
    }
    if (!valid(p))
        throw std::runtime_error("Invalid profile mask");
    return p;
}

inline constexpr const wchar_t *names[] = {L"Eco", L"Silencioso", L"Equilibrado", L"Rendimiento", L"Turbo"};

constexpr predator::Profile from_tile(unsigned i) noexcept {
    return static_cast<predator::Profile>(4 - i);
}
}
