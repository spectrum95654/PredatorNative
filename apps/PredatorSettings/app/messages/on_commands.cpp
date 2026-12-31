// Botones y listas (WM_COMMAND).
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_commands(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case controls_panel::mode_lights_message:
        if (ui.ready && !ui.close_pending && ui.saved.muted != (w != 0))
            toggle_rgb_power(h);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(w);
        auto code = HIWORD(w);
        auto source = reinterpret_cast<HWND>(l);
        if (!ui.ready || ui.updating || ui.close_pending)
            return 0;

        if (id == 900 && code == BN_CLICKED) {
            apply_theme(h, !ui.dark);
            if (!windows_theme::write(ui.dark))
                ui_status::show(h, L"No se pudo cambiar el tema de Windows");
            return 0;
        }
        if (id == 901 && code == BN_CLICKED) {
            credits_panel::show(ui.header.button(1));
            return 0;
        }
        if (id == RGB_POWER && code == BN_CLICKED) {
            toggle_rgb_power(h);
            return 0;
        }
        if ((id == settings_panel::prefs_export_id || id == settings_panel::prefs_import_id) &&
            code == BN_CLICKED) {
            transfer_preferences(h, id == settings_panel::prefs_import_id);
            return 0;
        }
        if (id == settings_panel::prefs_first_id && code == BN_CLICKED) {
            general_preferences(h);
            return 0;
        }
        if (ui.hotkeys.command(id, code))
            return 0;
        if (code == EN_KILLFOCUS) {
            if (ui.cooling.index(source) >= 0) {
                queue_cooling(h, ui.cooling.request_speed(source, true, true));
                return 0;
            }
            if (numeric_page(source) >= 0)
                commit_number(h, source);
            else
                commit_color(h, source, true);
            return 0;
        }
        if (code == EN_CHANGE) {
            commit_color(h, source, false);
            return 0;
        }
        if (id >= 200 && id <= 202 && code == CBN_SELCHANGE) {
            close_picker(h);
            switch_mode(id - 200);
            page_display();
            queue_rgb(h, id - 200);
            return 0;
        }
        if (code == CBN_SELCHANGE && source == ui.keyboard.direction) {
            queue_rgb(h, 0);
            return 0;
        }
        if (code == BN_CLICKED) {
            if (id >= cooling_panel::auto_id && id < cooling_panel::auto_id + 2 &&
                source == ui.cooling.autos[id - cooling_panel::auto_id]) {
                queue_cooling(h, ui.cooling.request_auto(id - cooling_panel::auto_id));
                return 0;
            }
            if (id >= MODULE && id < MODULE + 6) {
                int module = id - MODULE;
                show_page(h, module, ui.page);
                return 0;
            }
            if (id >= RGB_EFFECT && id < RGB_EFFECT + 9) {
                if (effects[id - RGB_EFFECT] != current_row().mode) {
                    close_picker(h);
                    select(current_row().effect, id - RGB_EFFECT);
                    switch_mode(ui.page);
                    page_display();
                    queue_rgb(h, ui.page);
                }
                return 0;
            }
            if (id >= RGB_ARROW && id < RGB_ARROW + 2) {
                if (selected(ui.keyboard.direction) != id - RGB_ARROW) {
                    select(ui.keyboard.direction, id - RGB_ARROW);
                    sync_rgb_actions();
                    queue_rgb(h, 0);
                }
                return 0;
            }
            if (id >= RGB_QUICK && id < RGB_QUICK + 8) {
                apply_quick_color(h, id - RGB_QUICK);
                return 0;
            }
            if (id == RGB_SAME) {
                same_color_everywhere(h);
                return 0;
            }
            if (id == RGB_PREVIEW) {
                pick_preview_zone();
                return 0;
            }
            if (id >= PICK_ZONE && id < PICK_ZONE + 4) {
                choose_color(h, ui.zone_color[id - PICK_ZONE]);
                return 0;
            }
            if (id >= PICK_AUX && id < PICK_AUX + 2) {
                choose_color(h, ui.aux[id - PICK_AUX].color);
                return 0;
            }
        }
        if (id == TIMER_SWITCH && code == BN_CLICKED && source == ui.timer && ui.hardware_page &&
            !ui.busy()) {
            if (auto requested = rgb::timer_switch_request(ui.timer_state, false))
                start_timer(h, requested);
            return 0;
        }
        return std::nullopt;
    }
    }
    return std::nullopt;
}
}
