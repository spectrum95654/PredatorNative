#include "host_internal.hpp"

namespace hotkeys_host {
namespace detail {

LRESULT CALLBACK receiver(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto cs = reinterpret_cast<CREATESTRUCTW *>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto host = reinterpret_cast<Host *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_QUERYENDSESSION)
        return TRUE;
    if (m == WM_CLOSE) {
        PostQuitMessage(0);
        return 0;
    }
    if (m == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    if (host) {
        try {
            if (m == WM_ENDSESSION && w) {
                host->overclock.stop();
                return 0;
            }
            if (m == predator_ipc::thermal_watch_message)
                return host->watch_thermal(static_cast<DWORD>(w), reinterpret_cast<HWND>(l)) ? 1 : 0;
            if (host->closing)
                return DefWindowProcW(h, m, w, l);
            static unsigned last_page = 5; // host process lifetime, never persisted
            if (m == predator_ipc::touchpad_get_message)
                return Host::touch_code(host->effective_touch());
            if (m == predator_ipc::touchpad_set_message)
                return 0; // Legacy write IPC deliberately rejected.
            if (m == predator_ipc::touchpad_osd_message && w <= 1) {
                host->show(predator::touchpad_osd(w == 1));
                return 0;
            }
            if (m == WM_TIMER && w == battery_osd_timer) {
                host->show_unplugged();
                return 0;
            }
            if (m == WM_TIMER && w == touch_refresh_timer) {
                KillTimer(h, touch_refresh_timer);
                gui_notify(predator_ipc::touchpad_state_message, Host::touch_code(host->effective_touch()));
                return 0;
            }
            if (m == WM_APP + 102 && w == 1)
                host->recover_touchpad(); // the runtime still processes the event below
            if (m == WM_TIMER && w == deferred_osd_timer) {
                host->show_deferred();
                return 0;
            }
            if (m == predator_ipc::page_get_message)
                return last_page + 1;
            if (m == predator_ipc::page_set_message) {
                if (w < 6)
                    last_page = static_cast<unsigned>(w);
                return 1;
            }
            if (m == host->taskbar_created && m != 0) {
                host->icon_added = false;
                host->sync_icon();
                return 0;
            }
            if (m == tray_message) {
                auto event = LOWORD(l);
                if (event == WM_CONTEXTMENU || (!host->version4 && event == WM_RBUTTONUP))
                    host->request_menu();
                else if (event == NIN_SELECT || event == NIN_KEYSELECT ||
                         (!host->version4 && event == WM_LBUTTONUP))
                    open_settings();
                return 0;
            }
            if (m == WM_TIMER && w == thermal_boot_timer) {
                KillTimer(h, thermal_boot_timer);
                if (thermal_runtime::remembered())
                    thermal_runtime::auto_before_launch(), thermal_runtime::launch(); // Si ya está activo, el segundo proceso sale solo.
                return 0;
            }
            if (m == WM_TIMER && w == auto_profile_timer) {
                host->automatic();
                return 0;
            }
            if (m == WM_TIMER && w == resume_rgb_timer) {
                host->restore_after_resume();
                return 0;
            }

            if (m == reload_message) {
                host->reload();
                return 0;
            }
            if (m == show_profile_message && w <= 4) {
                host->overclock_profile(static_cast<predator::Profile>(w));
                host->show(predator::profile_osd(static_cast<predator::Profile>(w)));
                return 0;
            }
            if (m == WM_POWERBROADCAST)
                host->power_event(w, l);
            if (m == WM_APP + 103 && w <= 4) {
                host->overclock_profile(static_cast<predator::Profile>(w));
                gui_notify(profile_message);
            }
            if (host->runtime && host->runtime->process(m, w, l)) {
                if (m == WM_APP + 100 || m == WM_APP + 101)
                    gui_notify(predator_ipc::mic_state_message);
                if (m == WM_APP + 102 || m == WM_POWERBROADCAST) {
                    gui_notify(predator_ipc::touchpad_state_message,
                               Host::touch_code(host->effective_touch()));
                }
                return m == WM_POWERBROADCAST ? TRUE : 0;
            }
        } catch (...) {}
    }
    return DefWindowProcW(h, m, w, l);
}
}
}
