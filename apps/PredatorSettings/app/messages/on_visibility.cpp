// Tamaño y visibilidad.
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_visibility(HWND h, UINT msg, WPARAM w, LPARAM) {
    switch (msg) {
    case refresh_visible_message:
        ui.visible_refresh_pending = false;
        if (ui.ready && IsWindowVisible(h) && !IsIconic(h) && !ui.close_pending) {
            if (ui.cooling_page && ui.thermal_page && ui.thermal)
                ui.thermal->show(true);
            if (cooling_visible(h) && !ui.cooling_due && !ui.busy())
                arm_cooling(h, ui.cooling_initial ? 1 : 0);
            if (ui.hardware_page) {
                settings_panel::show(true);
                sync_battery_events(h);
            }
            sync_settings();
        }
        return 0;
    case WM_DISPLAYCHANGE:
        ui.controls.display_dirty = true;
        [[fallthrough]];
    case WM_EXITSIZEMOVE:
        if (ui.ready)
            fit_window(h);
        return std::nullopt;
    case WM_SIZE:
        if (w == SIZE_MINIMIZED)
            KillTimer(h, HEADER_CLOCK_TICK);
        else if (ui.ready)
            PostMessageW(h, WM_TIMER, HEADER_CLOCK_TICK, 0);
        if (ui.header.hwnd()) {
            RECT rc{};
            GetClientRect(h, &rc);
            ui.header.place(rc.right, ui.dpi);
        }
        if (ui.ready && !ui.fitting) {
            if (w == SIZE_MINIMIZED) {
                ui.cpu_energy_panel.show(false);
                ui.controls.show(false);
                if (ui.thermal)
                    ui.thermal->show(false);
                KillTimer(h, BRIGHTNESS_TICK);
                ui.hotkeys.visible(false);
                stop_cooling(h);
                if (ui.hardware_page)
                    settings_panel::show(false);
                stop_battery_events(h);
            } else {
                if (ui.cooling_page) {
                    RECT actual{};
                    GetClientRect(h, &actual);
                    ui.cooling.resize_viewport(actual.bottom - px(settings::layout::panel_top),
                                               actual.right);
                    if (ui.thermal && ui.thermal_page)
                        ui.thermal->resize_viewport(actual.bottom - px(settings::layout::panel_top +
                                                                       cooling_panel::Panel::mode_height),
                                                    actual.right);
                }
                if (ui.cpu_page)
                    ui.cpu_energy_panel.show(true);
                if (ui.controls_page)
                    ui.controls.show(true);
                if (ui.thermal && ui.thermal_page)
                    ui.thermal->show(true);
                if (ui.hotkeys_page)
                    ui.hotkeys.visible(true);
                if (ui.hardware_page) {
                    settings_panel::show(true);
                    sync_battery_events(h);
                    sync_settings();
                }
                if (ui.cooling_page && IsIconic(h) == FALSE && ui.cooling_initial)
                    queue_visible_refresh(h);
                if (rgb_visible() && ui.page == 0)
                    SetTimer(h, BRIGHTNESS_TICK, 1000, nullptr);
            }
        }
        return std::nullopt;
    case WM_SHOWWINDOW:
        if (w)
            PostMessageW(h, WM_TIMER, HEADER_CLOCK_TICK, 0);
        else
            KillTimer(h, HEADER_CLOCK_TICK);
        if (ui.ready) {
            if (ui.controls_page)
                ui.controls.show(w != 0);
            if (!w && ui.thermal && ui.thermal_page)
                ui.thermal->show(false);
            ui.hotkeys.visible(w != 0);
            if (!w) {
                KillTimer(h, BRIGHTNESS_TICK);
                stop_cooling(h);
            } else
                queue_visible_refresh(h);
            if (w && rgb_visible() && ui.page == 0)
                SetTimer(h, BRIGHTNESS_TICK, 1000, nullptr);
        }
        return std::nullopt;
    case settings_panel::layout_changed_message:
        if (ui.controls_page || ui.hardware_page || ui.hotkeys_page || ui.thermal_page) {
            ui.system_scroll = 0;
            fit_window(h);
        }
        sync_battery_events(h);
        return 0;
    }
    return std::nullopt;
}
}
