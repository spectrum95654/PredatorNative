#pragma once
#include "predator/core/events.hpp"
#include <optional>
#include "predator/protocol/input_protocol.hpp"

namespace predator {
// Historical registry value did not follow actual touchpad toggles. Reference only.
std::optional<bool> touchpad_registry_reference();

// Combine independently observed software and firmware states, never infer a successful
// physical unlock from a software-only write.
inline std::optional<bool> effective_touchpad(std::optional<bool> windows,
                                              std::optional<bool> physical) noexcept {
    if (windows && !*windows)
        return false;
    return physical ? physical : windows;
}

// Read once, on demand, when the user clicks the touchpad button.
struct TouchpadSnapshot {
    bool enabled;
    bool external_mouse;
};

enum class TouchpadClick { Enable, Disable, NeedsMouse, PhysicalBlock, Unavailable };

// Enabling is always allowed; disabling requires a mouse so the user keeps a pointer.
constexpr TouchpadClick touchpad_click(std::optional<TouchpadSnapshot> s, bool physically_blocked) noexcept {
    if (!s)
        return TouchpadClick::Unavailable;
    if (!s->enabled)
        return TouchpadClick::Enable;
    if (physically_blocked)
        return TouchpadClick::PhysicalBlock;
    return s->external_mouse ? TouchpadClick::Disable : TouchpadClick::NeedsMouse;
}

// Accepts only an independently confirmed physical state, never toggles on a guess.
class TouchpadState {
    std::optional<bool> state_;

public:
    void invalidate() noexcept {
        state_.reset();
    }

    std::optional<bool> state() const noexcept {
        return state_;
    }

    bool confirm(bool enabled, const EventSink &sink) {
        auto before = state_;
        state_ = enabled;
        if ((before && *before == enabled) || !sink)
            return false;
        sink(TouchpadChanged{enabled});
        return true;
    }
};
}

#ifdef _WIN32
#include <windows.h>
#include <memory>

namespace predator {
// Native Windows Precision Touchpad switch. The physical APGeEvent remains separate.
std::optional<bool> windows_touchpad_enabled() noexcept;
// One SystemParametersInfo call: Windows switch plus external mouse presence.
std::optional<TouchpadSnapshot> windows_touchpad_snapshot() noexcept;
// Sends Windows' own touchpad toggle hotkey (Ctrl+Win+F24).
bool send_windows_touchpad_toggle() noexcept;

// Asynchronous WMI subscription; sends confirmed ON/OFF as wParam, no polling.
class TouchpadMonitor {
    struct Impl;
    std::unique_ptr<Impl> impl_;

public:
    TouchpadMonitor(HWND receiver, UINT message);
    ~TouchpadMonitor();
    TouchpadMonitor(const TouchpadMonitor &) = delete;
    TouchpadMonitor &operator=(const TouchpadMonitor &) = delete;
};
}
#endif
