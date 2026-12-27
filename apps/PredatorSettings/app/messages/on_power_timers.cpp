// Energía y temporizadores.
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_power_timers(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_POWERBROADCAST: {
        if (w == PBT_APMSUSPEND) {
            PostMessageW(h, WM_CLOSE, 0, 0);
            return TRUE;
        }
        bool refresh =
            w == PBT_APMPOWERSTATUSCHANGE || w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND;
        if (w == PBT_POWERSETTINGCHANGE && l) {
            const auto *data = reinterpret_cast<const POWERBROADCAST_SETTING *>(l);
            refresh = IsEqualGUID(data->PowerSetting, acdc_source) ||
                      IsEqualGUID(data->PowerSetting, battery_percent);
        }
        if (refresh && ui.controls_page)
            ui.controls.request();
        if (refresh && ui.hotkeys_page && !ui.close_pending)
            ui.hotkeys.refresh();
        if (refresh && battery_visible()) {
            // One shot: give the battery driver time to publish the changed state.
            if (!SetTimer(h, BATTERY_DEBOUNCE, 500, nullptr))
                settings_panel::refresh_battery();
        }
        return TRUE;
    }
    case WM_TIMER:
        if (w == HEADER_CLOCK_TICK) {
            refresh_header_clock(h);
            return 0;
        }
        if (w == HEADER_NOTICE_TICK) {
            KillTimer(h, HEADER_NOTICE_TICK);
            ui.header_notice.clear();
            ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
            return 0;
        }
        if (w == BRIGHTNESS_TICK) {
            if (ui.ready && rgb_visible() && ui.page == 0 && !ui.close_pending && IsWindowVisible(h) &&
                !IsIconic(h) && !ui.busy() && !ui.edits.pending() && !GetCapture() &&
                GetFocus() != ui.keyboard.brightness_value) {
                ui.brightness_pending = true;
                sync_settings();
            }
            return 0;
        }
        if (w == COOLING_TICK) {
            if (!ui.cooling_due)
                return 0;
            const auto now = GetTickCount64();
            if (now < ui.cooling_due)
                return 0;
            KillTimer(h, COOLING_TICK);
            ui.cooling_due = 0;
            if (cooling_visible(h)) {
                if (ui.busy() || ui.edits.pending())
                    arm_cooling(h);
                else
                    pump_cooling(h);
            }
            return 0;
        }
        if (w == RGB_DEBOUNCE) {
            flush_rgb(h);
            return 0;
        }
        if (w == BATTERY_DEBOUNCE) {
            KillTimer(h, BATTERY_DEBOUNCE);
            if (battery_visible())
                settings_panel::refresh_battery();
            return 0;
        }
        return std::nullopt;
    }
    return std::nullopt;
}
}
