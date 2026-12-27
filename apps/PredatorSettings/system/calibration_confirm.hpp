#pragma once

namespace calibration_confirm {
struct Sequence {
    static constexpr unsigned required = 10;
    unsigned count = 0;
    bool armed = false, cancelled = false;

    void press() noexcept {
        if (!cancelled && count < required)
            armed = true;
    }

    void disarm() noexcept {
        armed = false;
    }

    bool release() noexcept {
        if (!armed || cancelled || count >= required)
            return false;
        armed = false;
        ++count;
        return true;
    }

    void cancel() noexcept {
        count = 0;
        armed = false;
        cancelled = true;
    }

    bool complete() const noexcept {
        return !cancelled && count == required;
    }
};
}
