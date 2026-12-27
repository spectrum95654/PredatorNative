#include "rgb_queue.hpp"

namespace rgb {

// Only verified hardware values may be displayed or toggled.
std::optional<bool> timer_switch_value(std::optional<unsigned> observed, bool verifying) noexcept {
    if (verifying || !observed || (*observed != 0 && *observed != 30))
        return {};
    return *observed == 30;
}

std::optional<unsigned> timer_switch_request(std::optional<unsigned> observed, bool unsaved) noexcept {
    const auto value = timer_switch_value(observed, false);
    if (!value)
        return {};
    return unsaved ? *observed : (*value ? 0u : 30u);
}

bool EditQueue::pending() const noexcept {
    return pending_ != 0;
}

bool EditQueue::mark(unsigned page, std::uint64_t now) noexcept {
    if (page >= 3)
        return false;
    pending_ |= 1u << page;
    deadline_ = now + delay_ms;
    return true;
}

unsigned EditQueue::remaining(std::uint64_t now) const noexcept {
    return pending() && now < deadline_ ? static_cast<unsigned>(deadline_ - now) : 0;
}

unsigned EditQueue::take(std::uint64_t now, bool force) noexcept {
    if (!force && remaining(now))
        return 0;
    const auto result = pending_;
    pending_ = 0;
    return result;
}
}
