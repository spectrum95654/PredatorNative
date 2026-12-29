#include "runtime_internal.hpp"

namespace predator {

void Runtime::Impl::session_changed(SessionChange change) {
    if (stopping)
        return;
    if (change == SessionChange::Suspend && !suspended) {
        suspended = true;
        resume_seen = false;
        restart_pending = false;
        request_stop();
        locks.invalidate();
        touch.invalidate();
    } else if (change == SessionChange::Resume && !resume_seen) {
        resume_seen = true;
        if (!suspended)
            request_stop();
        suspended = false;
        locks.invalidate();
        touch.invalidate();
        if (worker.joinable())
            restart_pending = true;
        else
            start_sources();
    } else if (change == SessionChange::Unlock) {
        locks.invalidate();
        if (raw)
            locks.confirm(lock_keys_for_current_thread(), {});
        recover_listener();
        if (!suspended && options.touchpad && !pad)
            try {
                pad = std::make_unique<TouchpadMonitor>(hwnd, base + 2);
            } catch (...) {
                report("Touchpad WMI rebind failed");
            }
    }
}

bool Runtime::Impl::process(UINT m, WPARAM w, LPARAM l) {
    auto sink = [this](const Event &e) { emit(e); };
    if (m == WM_DEVICECHANGE && w == DBT_DEVICEARRIVAL && l) {
        auto hdr = reinterpret_cast<const DEV_BROADCAST_HDR *>(l);
        if (hdr->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE)
            recover_listener();
    }
    if (m == WM_INPUT && raw) {
        auto k = RawLockKeyMonitor::special_released(l);
        if (k) {
            switch (*k) {
            case SpecialKey::Predator:
                emit(PredatorRequested{});
                break;
            case SpecialKey::Caps:
            case SpecialKey::Num:
                PostMessageW(hwnd, base + 5, 0, 0);
                break;
            case SpecialKey::Microphone:
                break;
            }
        }
        return false;
    } // host still calls DefWindowProc
    if (m == base) {
        if (mic && w <= 1) {
            mic_muted = w != 0;
            emit(MicChanged{w != 0});
        }
        return true;
    }
    if (m == base + 1) {
        if (device) {
            if (w == 0) {
                mic.reset();
                try {
                    mic = std::make_unique<MicMuteMonitor>(hwnd, base);
                } catch (...) {
                    report("Microphone rebind failed");
                }
            }
            if (mic_muted.value_or(false))
                try {
                    set_all_microphones_muted(true);
                } catch (...) {
                    report("Microphone mute propagation failed");
                }
        }
        return true;
    }
    if (m == base + 2) {
        if (pad && w <= 1)
            touch.confirm(w != 0, sink);
        return true;
    }
    if (m == base + 3) {
        if (!suspended && !restart_pending && !stopping && w <= 4)
            emit(ProfileChanged{static_cast<Profile>(w)});
        return true;
    }
    if (m == base + 5) {
        if (raw)
            locks.confirm(lock_keys_for_current_thread(), sink);
        return true;
    }
    if (m == base + 4) {
        report(w == 1   ? "Profile blocked by power policy"
               : w == 2 ? "Profile transaction failed"
                        : "Profile HID listener stopped");
        return true;
    }
    if (session) {
        return session->process(m, w, l, [&](const Event &e) {
            if (auto s = std::get_if<SessionChanged>(&e))
                session_changed(s->change);
            emit(e);
        });
    }
    return false;
}
}
