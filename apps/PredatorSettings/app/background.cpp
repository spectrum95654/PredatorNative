// Fin de tareas en segundo plano y cierre.
#include "app.hpp"

namespace app {
// Normal close drains pending edits and retries a failed persistence operation.
void finish_close(HWND h) {
    if (ui.cooling_pending && !ui.busy()) {
        pump_cooling(h);
        if (ui.busy())
            return;
    }
    flush_rgb(h, true);
    if (ui.busy())
        return;
    if (ui.hotkeys.worker_handle())
        return;
    if (!ui.rgb_unsaved) {
        DestroyWindow(h);
        return;
    }
    // Retry only if an accepted RGB change could not be persisted.
    ui.work = Ui::Work::SaveRgb;
    try {
        ui.worker = std::thread([saved = ui.saved] {
            Ui::WorkResult r;
            try {
                preferences_store::save_lighting(saved);
                r.save_ok = true;
            } catch (...) {}
            ui.result = std::move(r);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        throw;
    }
}

void finish_work(HWND h) {
    if (!ui.worker.joinable())
        return;
    ui.worker.join();
    auto work = ui.work;
    auto result = std::move(ui.result);
    ui.work = Ui::Work::Idle;
    if (work == Ui::Work::SaveRgb) {
        if (!result.save_ok)
            throw std::runtime_error("Preferences not saved");
        DestroyWindow(h);
        return;
    }
    if (work == Ui::Work::CoolingRead || work == Ui::Work::CoolingWrite) {
        if (result.cooling_accepted)
            ui.cooling.accepted(*result.cooling_accepted);
        if (result.cooling_save_failed && !ui.close_pending)
            ui_status::show(h, L"Refrigeración aplicada; no se pudo guardar la preferencia");
        if (result.fans_read && (work == Ui::Work::CoolingWrite || sensor_read_allowed(&ui.cooling_sample)))
            ui.cooling.observe(result.fans, work == Ui::Work::CoolingWrite);
        if (cooling_visible(h) && sensor_read_allowed(&ui.cooling_sample) && result.channel) {
            ui.next_channel = next_sensor(*result.channel);
            ui.cooling.record(*result.channel, result.sensor, result.sensor_tick);
        }
        ui.cooling_sample.store(false, std::memory_order_release);
        cooling_enable(ui.cooling_pending.has_value());
    } else if (work == Ui::Work::RGB || work == Ui::Work::RGBBatch)
        ui.saved = std::move(result.saved);
    if (work == Ui::Work::RGBBatch) {
        for (auto c : ui.modules)
            EnableWindow(c, TRUE);
        if (result.batch_ok) {
            ui.rgb_unsaved = false;
            if (result.all_saved) {
                hotkeys_host::reload_preferences();
                if (ui.thermal)
                    ui.thermal->reload();
            }
            ui.failed_rgb = 0;
            populate(ui.saved);
            if (rgb_visible())
                page_display();
            else
                sync_rgb_actions();
        } else {
            ui.failed_rgb = 7;
            sync_rgb_actions();
        }
        if (result.batch_ok)
            rgb_title(h);
        else if (!ui.close_pending)
            ui_status::show(h, result.rgb_error.empty()
                                   ? L"RGB parcial; preferencias conservadas"
                                   : std::wstring(result.rgb_error.begin(), result.rgb_error.end()).c_str());
    } else if (work == Ui::Work::RGB) {
        ui.rgb_unsaved = result.rgb_unsaved;
        ui.failed_rgb = (ui.failed_rgb & ~result.succeeded) | result.failed;
        if (!result.rgb_error.empty())
            ui_status::show(h, std::wstring(result.rgb_error.begin(), result.rgb_error.end()).c_str());
        else
            rgb_title(h);
    } else if (work == Ui::Work::TimerRead || work == Ui::Work::TimerWrite) {
        if (result.timer_observed)
            ui.timer_state = result.timer_observed;
        if (!result.rgb_error.empty())
            ui_status::show(h, std::wstring(result.rgb_error.begin(), result.rgb_error.end()).c_str());
        if (work == Ui::Work::TimerRead) {
            ui.ec_brightness = result.ec_observed;
        }
    } else if (work == Ui::Work::BrightnessRead) {
        if (result.ec_observed)
            ui.ec_brightness = result.ec_observed;
        if (result.ec_observed && ui.ec_brightness && rgb::native_keyboard_brightness(*ui.ec_brightness) &&
            !ui.saved.muted && !ui.edits.pending() && !ui.close_pending && rgb_visible() && ui.page == 0 &&
            !GetCapture() && GetFocus() != ui.keyboard.brightness_value) {
            if (slider_pos(ui.keyboard.brightness) != static_cast<int>(*ui.ec_brightness)) {
                UiUpdate update;
                slider_set(ui.keyboard.brightness, *ui.ec_brightness);
                row_values(ui.keyboard);
                InvalidateRect(ui.rgb_preview, nullptr, FALSE);
            }
        }
    }
    if (work == Ui::Work::RGB || work == Ui::Work::RGBBatch) {
        ui.ec_brightness.reset();
        if (rgb_visible() && ui.page == 0)
            ui.brightness_pending = true;
    }
    timer_display();
    if (ui.close_pending) {
        finish_close(h);
    } else {
        sync_settings();
        arm_rgb(h);
        if (ui.cooling_pending && !ui.busy())
            pump_cooling(h);
        else
            arm_cooling(h);
    }
    if (work == Ui::Work::CoolingWrite && !result.cooling_error.empty() && !ui.close_pending &&
        cooling_visible(h)) {
        const auto &e = result.cooling_error;
        const wchar_t *reason = nullptr;
        if (e == "Thermal AUTO not confirmed")
            reason = L"AUTO no confirmado; selecciona Automático";
        else if (e == "Fan behavior changed" || e == "Manual mode changed")
            reason = L"Modo cambiado; selecciona de nuevo";
        else if (e == "Fan transaction failed; AUTO recovery not confirmed; restore AUTO immediately")
            reason = L"Restablece Automático de inmediato";
        else if (e == "Fan readback mismatch; inspect and restore AUTO" ||
                 e == "Manual fan readback mismatch")
            reason = L"Modo no confirmado; comprueba Automático";
        std::wstring message = reason ? reason : L"Refrigeración: operación no confirmada";
        ui_status::show(h, message.c_str());
    }
}
} // namespace app
