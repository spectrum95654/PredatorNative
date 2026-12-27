// Temporizador y brillo del teclado.
#include "app/app.hpp"

namespace app {
void timer_display() {
    if (!ui.timer)
        return;
    const auto value = rgb::timer_switch_value(ui.timer_state, false);
    const bool show = ui.hardware_page && value.has_value();
    visible(ui.timer, show);
    if (!show)
        return;
    const wchar_t *caption = *value ? L"Activado" : L"Desactivado";
    const bool enabled = !ui.busy() && !ui.close_pending;
    bool changed = text(ui.timer) != caption;
    if (changed)
        SetWindowTextW(ui.timer, caption);
    if ((IsWindowEnabled(ui.timer) != FALSE) != enabled) {
        EnableWindow(ui.timer, enabled);
        changed = true;
    }
    if (changed)
        InvalidateRect(ui.timer, nullptr, FALSE);
}

void start_brightness(HWND h) {
    if (ui.busy() || ui.close_pending)
        return;
    ui.brightness_pending = false;
    KillTimer(h, RGB_DEBOUNCE);
    ui.work = Ui::Work::BrightnessRead;
    timer_display();
    settings_panel::set_available(false);
    try {
        ui.worker = std::thread([] {
            Ui::WorkResult r;
            try {
                r.ec_observed = read_keyboard().brightness;
            } catch (...) {}
            ui.result = std::move(r);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        timer_display();
        settings_panel::set_available(!ui.close_pending);
        arm_rgb(h);
        throw;
    }
}

void sync_settings() {
    settings_panel::set_available(!ui.busy() && !ui.close_pending);
    if (ui.hardware_page && !ui.close_pending && !IsIconic(GetParent(ui.modules[0])) && !ui.busy() &&
        !ui.timer_requested) {
        ui.timer_requested = true;
        try {
            start_timer(GetParent(ui.modules[0]), {});
        } catch (...) {
            ui.timer_requested = false;
            throw;
        }
    }
    if (ui.brightness_pending && rgb_visible() && ui.page == 0 && !ui.close_pending &&
        !IsIconic(GetParent(ui.modules[0])) && !ui.busy() && !ui.edits.pending())
        start_brightness(GetParent(ui.modules[0]));
}

void start_timer(HWND h, std::optional<unsigned> requested) {
    if (ui.busy() || ui.close_pending)
        return;
    KillTimer(h, RGB_DEBOUNCE);
    ui.work = requested ? Ui::Work::TimerWrite : Ui::Work::TimerRead;
    timer_display();
    sync_settings();
    try {
        ui.worker = std::thread([requested] {
            Ui::WorkResult result;
            try {
                OperationLock lock;
                if (requested) {
                    try {
                        set_keyboard_timer(*requested != 0);
                        result.timer_observed = *requested;
                    } catch (const std::exception &e) {
                        result.rgb_error = e.what();
                    }
                } else {
                    auto state = read_keyboard();
                    result.timer_observed = state.timeout;
                    result.ec_observed = state.brightness;
                }
            } catch (...) {}
            ui.result = std::move(result);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        timer_display();
        sync_settings();
        arm_rgb(h);
        throw;
    }
}

void draw_timer(const DRAWITEMSTRUCT &d) {
    const auto value = rgb::timer_switch_value(ui.timer_state, false);
    gdi_engine::paint_host_toggle(d, value.value_or(false), value.has_value());
}
} // namespace app
