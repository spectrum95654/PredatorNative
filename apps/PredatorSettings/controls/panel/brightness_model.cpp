#include "brightness_model.hpp"

namespace controls_panel {

bool BrightnessModel::submit(unsigned value) noexcept {
    if (value > 100 || last_input == value)
        return false;
    last_input = value;
    pending = value;
    return true;
}

std::optional<unsigned> BrightnessModel::take() noexcept {
    auto value = pending;
    pending.reset();
    return value;
}

void BrightnessModel::observed(unsigned value) noexcept {
    last_input = value;
}

void BrightnessModel::completed(std::uint64_t now) noexcept {
    ignore_events_until = now + 250;
}

bool BrightnessModel::accept_event(unsigned value, bool busy, bool dragging, std::uint64_t now) const noexcept {
    return value <= 100 && !busy && !dragging && !pending && now >= ignore_events_until;
}
}
