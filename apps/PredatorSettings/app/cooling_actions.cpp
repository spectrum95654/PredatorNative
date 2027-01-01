// Refrigeración y control térmico.
#include "app.hpp"

namespace app {
bool cooling_visible(HWND h) {
    return ui.ready && IsWindowVisible(h) && ui.cooling_page && !ui.thermal_page &&
           cooling::monitor(true, false, thermal_panel::active() || (ui.thermal && ui.thermal->starting),
                            IsIconic(h) != FALSE, ui.close_pending);
}

void stop_cooling(HWND h) {
    if (ui.cooling_due || sensor_read_allowed(&ui.cooling_sample))
        ui.cooling.history.gap(GetTickCount64());
    ui.cooling_sample.store(false, std::memory_order_release);
    KillTimer(h, COOLING_TICK);
    ui.cooling_due = 0;
    ui.cooling_initial = true;
    ui.next_channel = SensorChannel::CpuRpm;
}

void arm_cooling(HWND h, UINT delay) {
    KillTimer(h, COOLING_TICK);
    ui.cooling_due = 0;
    if (cooling_visible(h)) {
        const UINT ms = delay ? delay : settings::cooling_interval_ms();
        ui.cooling_due = GetTickCount64() + ms;
        if (!SetTimer(h, COOLING_TICK, ms, nullptr))
            ui.cooling_due = 0;
    }
}

void cooling_enable(bool blocked) {
    ui.cooling.enable(blocked || thermal_panel::active());
}

void start_cooling(HWND h, std::optional<cooling::Request> request, bool full) {
    if (ui.busy() || thermal_panel::active() || (ui.thermal && ui.thermal->starting) ||
        (!request && !cooling_visible(h)))
        return;
    KillTimer(h, COOLING_TICK);
    ui.cooling_due = 0;
    KillTimer(h, RGB_DEBOUNCE);
    ui.cooling_sample.store(cooling_visible(h), std::memory_order_release);
    ui.work = request ? Ui::Work::CoolingWrite : Ui::Work::CoolingRead;
    cooling_enable(request.has_value() || full);
    sync_settings();
    timer_display();
    const auto channel = ui.next_channel;
    try {
        ui.worker = std::thread([request, full, channel] {
            Ui::WorkResult result;
            result.fans_read = request.has_value() || full;
            try {
                OperationLock lock;
                if (thermal_panel::active()) {
                    result.fans_read = false;
                    result.cooling_error = "Thermal control active";
                    ui.result = std::move(result);
                    return;
                }
                if (!request && !sensor_read_allowed(&ui.cooling_sample)) {
                    result.fans_read = false;
                    ui.result = std::move(result);
                    return;
                }
                if (request) {
                    try {
                        if (!cooling::valid(*request))
                            throw std::invalid_argument("Invalid fan request");
                        result.fans =
                            configure_fans(static_cast<uint16_t>(request->expected),
                                           request->mode == cooling::Mode::Manual ? request->mask : 0,
                                           request->mode == cooling::Mode::Maximum, request->cpu,
                                           request->gpu, request->channel);
                        result.cooling_accepted = *request;
                    } catch (const std::exception &e) {
                        result.cooling_error = e.what();
                    } catch (...) {
                        result.cooling_error = "Unknown fan error";
                    }
                }
                if (!request && result.fans_read) {
                    try {
                        result.fans = read_fans();
                    } catch (...) { /* Unknown initial fan state: keep controls fail-safe. */
                    }
                }
                if (!request && !full && sensor_read_allowed(&ui.cooling_sample)) {
                    // Las tres temperaturas en cada ciclo; una sola RPM, alternando.
                    result.temperatures = read_temperatures(true, &ui.cooling_sample);
                    result.channel = channel;
                    try {
                        result.sensor = read_sensor(channel, &ui.cooling_sample);
                    } catch (...) {}
                    result.sensor_tick = GetTickCount64();
                }
            } catch (const std::exception &e) {
                if (request)
                    result.cooling_error = e.what();
            } catch (...) {
                if (request)
                    result.cooling_error = "Unknown fan error";
            }
            if (result.cooling_accepted && result.cooling_accepted->mode == cooling::Mode::Manual) {
                try {
                    preferences_store::save_cooling(*result.cooling_accepted);
                } catch (...) {
                    result.cooling_save_failed = true;
                }
            }
            ui.result = std::move(result);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        cooling_enable(false);
        sync_settings();
        timer_display();
        arm_rgb(h);
        arm_cooling(h);
        throw;
    }
}

void pump_cooling(HWND h) {
    if (ui.busy())
        return;
    if (thermal_panel::active() || (ui.thermal && ui.thermal->starting)) {
        ui.cooling_pending.reset();
        stop_cooling(h);
        cooling_enable(true);
        return;
    }
    if (ui.cooling_pending) {
        auto request = *ui.cooling_pending;
        ui.cooling_pending.reset();
        start_cooling(h, request, true);
        return;
    }
    if (cooling_visible(h)) {
        const bool full = ui.cooling_initial;
        ui.cooling_initial = false;
        if (full) {
            ui.cooling.clear_rpms();
        }
        start_cooling(h, {}, full);
    }
}

void queue_cooling(HWND h, std::optional<cooling::Request> r) {
    if (!r || !cooling::valid(*r) || !cooling_visible(h) || ui.cooling_pending)
        return;
    if (r->mode != cooling::Mode::Auto) // Máximo o Personalizado: Térmico deja de ser la elección.
        thermal_runtime::remember(false);
    ui.cooling_pending = r;
    cooling_enable(true);
    if (!ui.busy())
        pump_cooling(h);
}

void ensure_thermal(HWND h) {
    if (ui.thermal)
        return;
    auto panel = std::make_unique<thermal_panel::Panel>();
    try {
        panel->create(h, ui.font, ui.heading, ui.help, ui.dpi,
                      settings::layout::panel_top + cooling_panel::Panel::mode_height);
    } catch (...) {
        if (panel->panel)
            DestroyWindow(panel->panel);
        throw;
    }
    panel->history = &ui.cooling.history;
    ui.thermal = std::move(panel);
}

void show_thermal_mode(HWND h, bool on) {
    if (on)
        ensure_thermal(h);
    ui.cooling.history.gap(GetTickCount64());
    if (on)
        stop_cooling(h);
    ui.thermal_page = on;
    for (auto c : ui.modules)
        InvalidateRect(c, nullptr, FALSE);
    ui.cooling.set_thermal(on);
    if (ui.thermal)
        ui.thermal->show(on && !IsIconic(h));
    if (!on) {
        ui.cooling.update_history_hint();
        ui.cooling_initial = true;
        ui.cooling.observe({}, true);
        ui.cooling.clear_rpms();
        cooling_enable(true);
    }
    fit_window(h);
}

void exit_thermal_mode(HWND h, cooling::Mode m) {
    show_thermal_mode(h, false);
    queue_cooling(h, ui.cooling.request_for(m, 0u));
    if (!ui.cooling_pending && ui.work != Ui::Work::CoolingWrite) {
        arm_cooling(h, 1);
    }
}

void select_cooling_mode(HWND h) {
    int i = ui.cooling.selected_mode();
    if (i < 0 || i > 3)
        return;
    if (ui.thermal_exit || (ui.thermal && ui.thermal->starting)) {
        ui.cooling.select_mode();
        return;
    }
    if (i == 3) {
        if (ui.thermal_page) {
            if (ui.thermal)
                ui.thermal->start(); // Reintento; no hace nada si ya está activo.
            return;
        }
        if (ui.cooling_pending || ui.work == Ui::Work::CoolingWrite) {
            ui.cooling.select_mode();
            return;
        }
        show_thermal_mode(h, true);
        if (ui.thermal)
            ui.thermal->start();
        return;
    }
    thermal_runtime::remember(false); // Se eligió Auto, Máximo o Personalizado.
    if (!ui.thermal_page) {
        queue_cooling(h, ui.cooling.request_mode());
        return;
    }
    auto m = static_cast<cooling::Mode>(i);
    ui.cooling.select_mode();
    if (thermal_panel::active()) {
        if (thermal_runtime::stop()) {
            ui.thermal_exit = m;
            ui_status::show(h, L"Deteniendo control térmico…");
        } else
            ui_status::show(h, L"No se pudo detener el control térmico");
        return;
    }
    exit_thermal_mode(h, m);
}
} // namespace app
