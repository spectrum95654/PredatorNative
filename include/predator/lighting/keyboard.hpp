#pragma once
#include "predator/protocol/config_protocol.hpp"
#include <iosfwd>

namespace predator {
KeyboardState read_keyboard(std::ostream *trace = nullptr);
void set_keyboard_timer(bool enabled, std::ostream *trace = nullptr);
void set_keyboard_brightness(unsigned brightness, std::ostream *trace = nullptr, bool force = false);
}

#include "predator/core/events.hpp"
#include "predator/protocol/input_protocol.hpp"
#include <optional>

namespace predator {
struct LockKeys {
    bool caps, num;
};

LockKeys lock_keys_for_current_thread();

class LockKeyState {
    std::optional<LockKeys> last_;

public:
    void invalidate() noexcept {
        last_.reset();
    }

    // Input must be state confirmed by keyboard message queue, not guessed from a toggle.
    void confirm(LockKeys now, const EventSink &sink) {
        auto old = last_;
        last_ = now;
        if (!old || !sink)
            return;
        if (old->caps != now.caps)
            sink(CapsChanged{now.caps});
        if (old->num != now.num)
            sink(NumChanged{now.num});
    }
};
}
#ifdef _WIN32
#include <windows.h>

namespace predator {
// Explicit host opt-in. One raw keyboard registration per process; does not suppress keys.
// Receives key-release notification, NOT a confirmed global toggle state.
class RawLockKeyMonitor {
public:
    explicit RawLockKeyMonitor(HWND receiver);
    ~RawLockKeyMonitor();
    RawLockKeyMonitor(const RawLockKeyMonitor &) = delete;
    RawLockKeyMonitor &operator=(const RawLockKeyMonitor &) = delete;
    static std::optional<SpecialKey> special_released(LPARAM raw_input);
};
}
#endif
