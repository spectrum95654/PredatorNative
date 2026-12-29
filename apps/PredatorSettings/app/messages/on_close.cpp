// Cierre de la ventana.
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_close(HWND h, UINT msg, WPARAM, LPARAM) {
    switch (msg) {
    case WM_CLOSE:
        if (ui.close_pending)
            return 0;
        {
            auto focused = GetFocus();
            try {
                commit_number(h, focused);
                commit_color(h, focused, true);
                queue_cooling(h, ui.cooling.request_speed(focused, true, true));
            } catch (...) { /* Invalid or unscheduled input must not prevent dismissal. */
            }
            close_picker(h, false, false);
        }
        KillTimer(h, BRIGHTNESS_TICK);
        ui.close_pending = true;
        ui.controls.show(false);
        ui.hotkeys.close();
        stop_cooling(h);
        settings_panel::begin_close();
        stop_battery_events(h);
        KillTimer(h, RGB_DEBOUNCE);
        EnableWindow(h, FALSE);
        ShowWindow(h, SW_HIDE);
        finish_close(h);
        return 0;
    case WM_DESTROY:
        KillTimer(h, HEADER_CLOCK_TICK);
        KillTimer(h, HEADER_NOTICE_TICK);
        KillTimer(h, BRIGHTNESS_TICK);
        ui.controls.show(false);
        ui.hotkeys.close();
        stop_cooling(h);
        ui.ready = false;
        ui.close_pending = true;
        stop_battery_events(h);
        KillTimer(h, RGB_DEBOUNCE);
        PostQuitMessage(0);
        return 0;
    }
    return std::nullopt;
}
}
