// Avisos de térmica, atajos, micrófono y touchpad.
#include "handlers.hpp"
#include "../../hotkeys/turbo_oc/turbo_oc_logic.hpp"

namespace app::messages {
std::optional<LRESULT> on_services(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case predator_ipc::thermal_state_message: {
        const bool running = thermal_panel::active();
        ui.controls.request(true);
        if (running) {
            ui.cooling_pending.reset();
            stop_cooling(h);
            if (ui.cooling_page && !ui.thermal_page)
                show_thermal_mode(h, true);
        }
        if (ui.thermal) {
            ui.thermal->state_changed(w);
            if (running && ui.thermal_exit)
                EnableWindow(ui.thermal->toggle, FALSE);
        }
        if (!running && ui.thermal_exit) {
            auto target = *ui.thermal_exit;
            ui.thermal_exit.reset();
            if (cooling::thermal_exit_confirmed(running, static_cast<unsigned>(w)) && ui.cooling_page &&
                ui.thermal_page && !ui.close_pending) {
                ui_status::show(h, L"");
                exit_thermal_mode(h, target);
            } else
                ui_status::show(h, L"Control térmico detenido sin confirmación de AUTO");
        }
        return 0;
    }
    case hotkeys_host::profile_error_message:
        ui_status::show(h, L"Perfil no confirmado");
        return 0;
    case predator_ipc::overclock_error_message:
        ui_status::show(h, static_cast<turbo_oc::Result>(w) == turbo_oc::Result::ApplyFailed
                               ? L"No se pudo aplicar el overclock de GPU."
                               : L"No se pudo quitar el overclock de GPU.");
        return 0;
    case predator_ipc::mic_state_message:
        if (ui.controls_page && ui.controls.panel)
            ui.controls.refresh_audio(false);
        return 0;
    case predator_ipc::touchpad_state_message:
        if (ui.controls_page && ui.controls.panel)
            ui.controls.touch_state(static_cast<unsigned>(w));
        return 0;
    case predator_ipc::touchpad_result_message:
        if (ui.controls.panel) {
            ui.controls.touch_pending = false;
            ui.controls.touch_state(static_cast<unsigned>(l));
            if (ui.controls_page && w != 1)
                ui_status::show(h,
                                w == 2 ? L"Bloqueo físico; usa Fn" : L"No se pudo cambiar el touchpad");
        }
        return 0;
    case hotkeys_host::state_message:
        ui.hotkeys.state_changed();
        return 0;
    case hotkeys_host::profile_message:
        if (!ui.close_pending) {
            ui.hotkeys.refresh();
            ui.controls.request(true);
        }
        return 0;
    case settings_panel::work_started_message:
        KillTimer(h, RGB_DEBOUNCE);
        timer_display();
        return 0;
    case WM_APP + 183:
        if (ui.thermal && ui.thermal_page) {
            ui.thermal->update_hint(thermal_panel::active());
            InvalidateRect(ui.thermal->graph, nullptr, FALSE);
        }
        return 0;
    }
    return std::nullopt;
}
}
