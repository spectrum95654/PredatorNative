#pragma once
#include <cstdint>
#include <optional>

namespace controls_panel {
// UI-thread state: only the newest distinct user value is queued. Notifications
// never request a hardware read, and cannot overwrite a drag or its trailing writes.
struct BrightnessModel {
    std::optional<unsigned> last_input, pending;
    std::uint64_t ignore_events_until = 0;

    bool submit(unsigned value) noexcept {
        if (value > 100 || last_input == value)
            return false;
        last_input = value;
        pending = value;
        return true;
    }

    std::optional<unsigned> take() noexcept {
        auto value = pending;
        pending.reset();
        return value;
    }

    void observed(unsigned value) noexcept {
        last_input = value;
    }

    void completed(std::uint64_t now) noexcept {
        ignore_events_until = now + 250;
    }

    bool accept_event(unsigned value, bool busy, bool dragging, std::uint64_t now) const noexcept {
        return value <= 100 && !busy && !dragging && !pending && now >= ignore_events_until;
    }
};
}
