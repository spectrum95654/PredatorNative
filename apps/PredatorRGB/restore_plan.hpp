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

    void a4_done(unsigned i) noexcept;

    bool needs_a0() const noexcept;

    void a0_done(bool ok) noexcept;
};

RestorePlan restore_plan(const Preferences &p);
}
