// Restauración de luces al iniciar o desbloquear (--restore).
#include "app/app.hpp"

namespace app {
// Same global hardware mutex as the existing libraries; nested acquisition is recursive on Windows.
void apply_lights(const rgb::Preferences &p, LedAvailability policy) {
    auto adjusted = p;
    std::optional<unsigned> keyboard;
    if (p.devices[0].active) {
        auto e = *p.devices[0].active;
        auto m = rgb::remembered(p, LedTarget::Keyboard, e);
        keyboard = p.muted ? 0u : rgb::keyboard_brightness(m.brightness);
        if (!p.muted) {
            m.brightness = *keyboard ? *keyboard : 100u;
            rgb::remember(adjusted, LedTarget::Keyboard, m, true);
        }
    }
    auto batch = rgb::active_reports(adjusted);
    if (p.muted)
        batch.erase(std::remove_if(batch.begin(), batch.end(),
                                   [](const auto &l) { return l.target == LedTarget::Keyboard; }),
                    batch.end());
    if (batch.empty() && !keyboard)
        return;
    if (!batch.empty())
        set_lights(batch, policy);
    if (keyboard)
        set_keyboard_brightness(*keyboard, nullptr, true);
}

// Both logon and resume invoke this same full RGB restore path.
int restore() {
    Handle gate{CreateMutexW(nullptr, FALSE, predator_ipc::restore_gate)};
    if (!gate.h)
        return 2;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    std::optional<rgb::Preferences> snapshot;
    rgb::RestorePlan plan;
    for (unsigned attempt = 0; attempt < rgb::restore_attempts; ++attempt) {
        try {
            OperationLock transaction;
            auto current = preferences_store::load().lighting;
            if (!snapshot || rgb::preferences_changed(*snapshot, current)) {
                plan = rgb::restore_plan(current);
                snapshot = std::move(current);
            }
            for (unsigned i = 0; i < 3; ++i)
                if (plan.pending & (1u << i)) {
                    try {
                        set_lights(plan.targets[i]);
                        plan.a4_done(i);
                    } catch (...) {}
                }
            if (plan.needs_a0()) {
                try {
                    set_keyboard_brightness(*plan.keyboard, nullptr, true);
                    plan.a0_done(true);
                } catch (...) {
                    plan.a0_done(false);
                }
            }
            if (!plan.pending)
                return 0;
        } catch (...) {}
        if (attempt + 1 < rgb::restore_attempts)
            Sleep(3000u * (attempt + 1));
    }
    return 2;
}

// Use the same complete A4/A0 batch as the general illumination switch.
// One retry, no persistent process; reload preferences on each attempt.
int restore_after_unlock() {
    Handle gate{CreateMutexW(nullptr, FALSE, predator_ipc::restore_gate)};
    if (!gate.h)
        return 2;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    try {
        OperationLock transaction;
        apply_lights(preferences_store::load().lighting);
        return 0;
    } catch (...) {}
    Sleep(3000);
    // If the batch failed, retain independent recovery of available destinations.
    try {
        OperationLock transaction;
        auto plan = rgb::restore_plan(preferences_store::load().lighting);
        for (unsigned i = 0; i < 3; ++i)
            if (plan.pending & (1u << i)) {
                try {
                    set_lights(plan.targets[i]);
                    plan.a4_done(i);
                } catch (...) {}
            }
        if (plan.needs_a0()) {
            try {
                set_keyboard_brightness(*plan.keyboard, nullptr, true);
                plan.a0_done(true);
            } catch (...) {
                plan.a0_done(false);
            }
        }
        return plan.pending ? 2 : 0;
    } catch (...) {
        return 2;
    }
}
} // namespace app
