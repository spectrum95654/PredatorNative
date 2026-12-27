#pragma once
#include "predator/core/events.hpp"
#include <windows.h>

namespace predator {
// Attach to caller HWND; call process from its window procedure. No extra thread.
class SessionMonitor {
    HWND hwnd_;

public:
    explicit SessionMonitor(HWND);
    ~SessionMonitor();
    SessionMonitor(const SessionMonitor &) = delete;
    SessionMonitor &operator=(const SessionMonitor &) = delete;
    bool process(UINT, WPARAM, LPARAM, const EventSink &) const;
};
}
