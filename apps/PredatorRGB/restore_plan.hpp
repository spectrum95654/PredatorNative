#pragma once
#include "rgb_preferences.hpp"
#include "rgb_queue.hpp"

namespace rgb {
inline constexpr unsigned restore_keyboard_brightness = 8u;
inline constexpr unsigned restore_attempts = 4;

struct RestorePlan {
    std::array<std::vector<LedSettings>, 3> targets;
    std::optional<unsigned> keyboard;
    unsigned pending = 0;

    void a4_done(unsigned i) noexcept {
        pending &= ~(1u << i);
        if (i == 0 && keyboard)
            pending |= restore_keyboard_brightness;
    }

    bool needs_a0() const noexcept {
        return keyboard && ((pending & restore_keyboard_brightness) || (pending & 1u));
    }

    void a0_done(bool ok) noexcept {
        if (ok)
            pending &= ~restore_keyboard_brightness;
        else
            pending |= restore_keyboard_brightness;
    }
};

inline RestorePlan restore_plan(const Preferences &p) {
    RestorePlan plan;
    auto adjusted = p;
    if (p.devices[0].active) {
        auto m = remembered(p, LedTarget::Keyboard, *p.devices[0].active);
        plan.keyboard = p.muted ? 0u : keyboard_brightness(m.brightness);
        plan.pending |= restore_keyboard_brightness;
        if (!p.muted) {
            m.brightness = *plan.keyboard ? *plan.keyboard : 100u;
            remember(adjusted, LedTarget::Keyboard, m, true);
        }
    }
    for (const auto &l : active_reports(adjusted)) {
        if (p.muted && l.target == LedTarget::Keyboard)
            continue;
        auto i = target_index(l.target);
        plan.targets[i].push_back(l);
        plan.pending |= 1u << i;
    }
    return plan;
}
}
