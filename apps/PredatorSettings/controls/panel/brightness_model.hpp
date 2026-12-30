#pragma once
#include <cstdint>
#include <optional>

namespace controls_panel {
// UI-thread state: only the newest distinct user value is queued. Notifications
// never request a hardware read, and cannot overwrite a drag or its trailing writes.
struct BrightnessModel {
    std::optional<unsigned> last_input, pending;
    std::uint64_t ignore_events_until = 0;

    bool submit(unsigned value) noexcept;

    std::optional<unsigned> take() noexcept;

    void observed(unsigned value) noexcept;

    void completed(std::uint64_t now) noexcept;

    bool accept_event(unsigned value, bool busy, bool dragging, std::uint64_t now) const noexcept;
};
}
