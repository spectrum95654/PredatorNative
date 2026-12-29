#include "calibration_confirm.hpp"

namespace calibration_confirm {

void Sequence::press() noexcept {
    if (!cancelled && count < required)
        armed = true;
}

void Sequence::disarm() noexcept {
    armed = false;
}

bool Sequence::release() noexcept {
    if (!armed || cancelled || count >= required)
        return false;
    armed = false;
    ++count;
    return true;
}

void Sequence::cancel() noexcept {
    count = 0;
    armed = false;
    cancelled = true;
}

bool Sequence::complete() const noexcept {
    return !cancelled && count == required;
}
}
