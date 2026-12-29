#include "predator/core/session.hpp"
#include <wtsapi32.h>
#include <optional>
#include <stdexcept>

namespace predator {
SessionMonitor::SessionMonitor(HWND h) : hwnd_(h) {
    if (!IsWindow(h) || !WTSRegisterSessionNotification(h, NOTIFY_FOR_THIS_SESSION))
        throw std::runtime_error("WTS registration failed");
}

SessionMonitor::~SessionMonitor() {
    WTSUnRegisterSessionNotification(hwnd_);
}

bool SessionMonitor::process(UINT msg, WPARAM w, LPARAM, const EventSink &sink) const {
    std::optional<SessionChange> c;
    if (msg == WM_WTSSESSION_CHANGE) {
        switch (w) {
        case WTS_SESSION_LOCK:
            c = SessionChange::Lock;
            break;
        case WTS_SESSION_UNLOCK:
            c = SessionChange::Unlock;
            break;
        case WTS_SESSION_LOGON:
            c = SessionChange::Logon;
            break;
        case WTS_SESSION_LOGOFF:
            c = SessionChange::Logoff;
            break;
        }
    } else if (msg == WM_POWERBROADCAST) {
        switch (w) {
        case PBT_APMPOWERSTATUSCHANGE:
            c = SessionChange::PowerChanged;
            break;
        case PBT_APMSUSPEND:
            c = SessionChange::Suspend;
            break;
        case PBT_APMRESUMEAUTOMATIC:
        case PBT_APMRESUMESUSPEND:
            c = SessionChange::Resume;
            break;
        }
    }
    if (!c || !sink)
        return false;
    sink(SessionChanged{*c});
    return true;
}
}
