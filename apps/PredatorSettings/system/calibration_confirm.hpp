#pragma once

namespace calibration_confirm {
struct Sequence {
    static constexpr unsigned required = 10;
    unsigned count = 0;
    bool armed = false, cancelled = false;

    void press() noexcept;

    void disarm() noexcept;

    bool release() noexcept;

    void cancel() noexcept;

    bool complete() const noexcept;
};
}
