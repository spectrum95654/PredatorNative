#pragma once
#include <cstdint>
#include <optional>
#include "predator/protocol/lighting_protocol.hpp"

namespace rgb {
struct BrightnessRoute {
    bool a4, a0;
};

// A0 controls only the keyboard; A4 still configures colors/effects.
constexpr BrightnessRoute brightness_route(predator::LedTarget target, bool brightness_only) noexcept {
    return target == predator::LedTarget::Keyboard ? BrightnessRoute{!brightness_only, true}
                                                   : BrightnessRoute{true, false};
}

constexpr unsigned keyboard_brightness(unsigned n) noexcept {
    return n >= 100 ? 100 : ((n + 12) / 25) * 25;
}

constexpr bool native_keyboard_brightness(unsigned n) noexcept {
    return n <= 100 && n % 25 == 0;
}

// Only verified hardware values may be displayed or toggled.
inline std::optional<bool> timer_switch_value(std::optional<unsigned> observed, bool verifying) noexcept {
    if (verifying || !observed || (*observed != 0 && *observed != 30))
        return {};
    return *observed == 30;
}

inline std::optional<unsigned> timer_switch_request(std::optional<unsigned> observed, bool unsaved) noexcept {
    const auto value = timer_switch_value(observed, false);
    if (!value)
        return {};
    return unsaved ? *observed : (*value ? 0u : 30u);
}

// UI-thread only. A single deadline coalesces edits; a stale WM_TIMER cannot
// consume a newer edit early. No periodic timer is required while idle.
class EditQueue {
    unsigned pending_ = 0;
    std::uint64_t deadline_ = 0;

public:
    static constexpr std::uint64_t delay_ms = 300;

    bool pending() const noexcept {
        return pending_ != 0;
    }

    bool mark(unsigned page, std::uint64_t now) noexcept {
        if (page >= 3)
            return false;
        pending_ |= 1u << page;
        deadline_ = now + delay_ms;
        return true;
    }

    unsigned remaining(std::uint64_t now) const noexcept {
        return pending() && now < deadline_ ? static_cast<unsigned>(deadline_ - now) : 0;
    }

    unsigned take(std::uint64_t now, bool force = false) noexcept {
        if (!force && remaining(now))
            return 0;
        const auto result = pending_;
        pending_ = 0;
        return result;
    }
};
}
