#include "controls_panel.hpp"
#include <GDIWidgets.hpp>

namespace controls_panel {

void Panel::request(bool force_battery) {
    if (!shown)
        return;
    if (worker.joinable()) {
        resample |= force_battery; // Se repite al terminar la lectura en curso.
        return;
    }
    resample = false;
    sample_active = true;
    auto target = panel;
    auto serial = generation;
    worker = predator::wmi::post(predator::wmi::TaskQueue::Telemetry, [this, force_battery, target,
                                                                       serial] {
        Sample next;
        next.valid = GetSystemPowerStatus(&next.sys) != FALSE;
        try {
            const auto now = GetTickCount64();
            const bool read_battery =
                force_battery || !battery_tick || now - battery_tick >= 15000 ||
                (next.valid && sample.valid && next.sys.ACLineStatus != sample.sys.ACLineStatus);
            next.source = sample.source;
            next.battery = sample.battery;
            next.modules = sample.modules;
            if (sample_active && read_battery) {
                next.source.reset();
                next.modules = read_module_state();
                try {
                    const auto status = predator::profile_status();
                    next.source = status.source;
                    next.modules.profile = status.current;
                } catch (...) {}
                try {
                    next.battery = predator::read_battery_telemetry(false);
                } catch (...) {
                    next.battery = {};
                }
                battery_tick = now;
            }
        } catch (...) {}
        sample = std::move(next);
        PostMessageW(target, sample_message, serial, 0);
    });
}

void Panel::apply_sample() {
    if (worker.joinable())
        worker.join();
    if (!shown)
        return;
    auto &s = sample;
    const bool charge_known = s.valid && s.sys.BatteryLifePercent <= 100;
    set(battery, charge_known ? std::to_wstring(s.sys.BatteryLifePercent) + L" %" : L"—");
    SendMessageW(bar, PBM_SETPOS, charge_known ? s.sys.BatteryLifePercent : 0, 0);
    EnableWindow(bar, charge_known);
    const unsigned level = charge_known ? s.sys.BatteryLifePercent : 101u;
    const bool charging = s.battery.flow && *s.battery.flow == predator::BatteryFlow::Charging;
    auto icon = dark_ui::PG::ActionBattery;
    if (s.source && *s.source == predator::PowerSource::UsbPd)
        icon = dark_ui::PG::ExtraUsbPd;
    else if (s.source ? *s.source == predator::PowerSource::AC : s.valid && s.sys.ACLineStatus == 1)
        icon = dark_ui::PG::ExtraAcPlug;
    if (level != battery_level || charging != battery_charging || icon != source_icon) {
        battery_level = level;
        battery_charging = charging;
        source_icon = icon;
        gdi_engine::ProgressOptions look;
        look.label = gdi_engine::ProgressLabel::Hidden;
        look.status = level <= 15   ? gdi_engine::ProgressStatus::Error
                      : level <= 30 ? gdi_engine::ProgressStatus::Warning
                                    : gdi_engine::ProgressStatus::Success;
        gdi_engine::set_progress_options(bar, look);
        for (RECT r : {RECT{px(28), px(12), px(82), px(62)}, RECT{px(30), px(78), px(52), px(100)}})
            InvalidateRect(panel, &r, FALSE);
    }
    set(battery_flow, s.battery.flow
                          ? (*s.battery.flow == predator::BatteryFlow::Charging      ? L"Cargando"
                             : *s.battery.flow == predator::BatteryFlow::Discharging ? L"Descargando"
                                                                                     : L"En reposo")
                          : L"—");
    set(battery_detail, s.source                             ? predator::power_source_name(*s.source)
                        : s.valid && s.sys.ACLineStatus == 1 ? L"Conectado"
                        : s.valid && s.sys.ACLineStatus == 0 ? L"Batería"
                                                             : L"Fuente —");
    if (s.battery.rate_mw) {
        wchar_t text[32]{};
        swprintf_s(text, L"%.1f W", std::abs(static_cast<double>(*s.battery.rate_mw)) / 1000.0);
        set(battery_rate, text);
    } else
        set(battery_rate, L"");
    if (s.valid && s.sys.BatteryLifeTime != DWORD(-1)) {
        auto minutes = s.sys.BatteryLifeTime / 60;
        set(battery_time,
            std::to_wstring(minutes / 60) + L" h " + std::to_wstring(minutes % 60) + L" min restantes");
    } else
        set(battery_time, L"");
    show_modules();
    if (resample)
        request(true);
}

void Panel::touch_state(unsigned state) {
    touch_enabled = state == 0 ? std::nullopt : std::optional<bool>(state == 2);
    set(touchpad, state == 2   ? L"Touchpad activo"
                  : state == 1 ? L"Touchpad bloqueado"
                               : L"Touchpad sin confirmar");
    state_button(touchpad, gdi_engine::Glyph::Count,
                 state == 0   ? -1
                 : state == 2 ? 1
                              : 0,
                 state == 1 ? gdi_engine::predator_action_icon<dark_ui::PG::OsdTouchpadDisabled>
                            : gdi_engine::predator_action_icon<dark_ui::PG::OsdTouchpadEnabled>);
    // Siempre pulsable: el clic es el que comprueba Windows y el mouse.
    gdi_engine::set_native_enabled(touchpad, true);
    gdi_engine::set_gdi_engine_tooltip(touchpad, L"Activar o desactivar touchpad");
}

// 0 desconocido, 1 bloqueado, 2 activo (incluye el bloqueo físico que conoce el residente).
unsigned Panel::host_touch_code() {
    DWORD_PTR observed = 0;
    if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr))
        SendMessageTimeoutW(host, predator_ipc::touchpad_get_message, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                            150, &observed);
    return static_cast<unsigned>(observed);
}

// Única lectura de mouse/touchpad: al hacer clic. Sin sondeo ni notificaciones.
void Panel::toggle_touchpad() {
    if (touch_pending)
        return;
    const auto snapshot = predator::windows_touchpad_snapshot();
    const bool blocked = snapshot && snapshot->enabled && host_touch_code() == 1;
    const auto action = predator::touchpad_click(snapshot, blocked);
    if (action == predator::TouchpadClick::Unavailable)
        ui_status::show(parent, L"Touchpad no disponible (requiere Windows 11 24H2)");
    else if (action == predator::TouchpadClick::NeedsMouse)
        ui_status::show(parent, L"Conecta un mouse para desactivar el touchpad");
    else if (action == predator::TouchpadClick::PhysicalBlock)
        ui_status::show(parent, L"Bloqueo físico; usa Fn+F10");
    else {
        touch_target = action == predator::TouchpadClick::Enable;
        // El temporizador confirma el resultado; Windows aplica el atajo de forma asíncrona.
        if (predator::send_windows_touchpad_toggle() &&
            SetTimer(panel, touch_verify_timer, 400, nullptr))
            touch_pending = true;
        else
            ui_status::show(parent, L"No se pudo cambiar el touchpad");
    }
}

void Panel::verify_touchpad() {
    KillTimer(panel, touch_verify_timer);
    touch_pending = false;
    const auto snapshot = predator::windows_touchpad_snapshot();
    unsigned code = host_touch_code();
    if (!code && snapshot)
        code = snapshot->enabled ? 2 : 1;
    touch_state(code);
    if (!snapshot || snapshot->enabled != touch_target)
        ui_status::show(parent, L"Windows no cambió el touchpad");
    else if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr))
        PostMessageW(host, predator_ipc::touchpad_osd_message, code == 2 ? 1 : 0, 0);
}

void Panel::initialize() {
    if (!shown)
        return;
    UpdateWindow(parent);
    UpdateWindow(panel);
    updating = true;
    SendMessageW(bright, TBM_SETLINESIZE, 0, 1);
    SendMessageW(bright, TBM_SETPAGESIZE, 0, 1);
    EnableWindow(bright, FALSE);
    select(projection, SystemActions::Projection());
    audio.Open(panel, audio_message, generation);
    refresh_audio(true);
    radios.Open(panel, radio_message, generation);
    refresh_radios();
    refresh_taskbar();
    start_windows_toggles();
    touch_state(host_touch_code());
    updating = false;
    request_brightness(true);
    request(true);
    SetTimer(panel, 1, 15000, nullptr);
}

void Panel::show(bool b) {
    if (!panel || shown == b)
        return;
    shown = b;
    if (b) {
        ++generation;
        brightness_ready = false;
        EnableWindow(bright, FALSE);
        ShowWindow(panel, SW_SHOW);
        PostMessageW(panel, initialize_message, generation, 0);
    } else {
        sample_active = false;
        KillTimer(panel, 1);
        KillTimer(panel, touch_verify_timer);
        touch_pending = false;
        stop_windows_toggles();
        if (brightness_notify) {
            UnregisterPowerSettingNotification(brightness_notify);
            brightness_notify = nullptr;
        }
        brightness_events.reset();
        brightness_event_attempted = false;
        SendMessageW(frequency, CB_SHOWDROPDOWN, FALSE, 0);
        brightness_read_pending = false;
        request_brightness();
        audio.Close();
        radios.Close();
        ShowWindow(panel, SW_HIDE);
    }
}

// Joins this panel's jobs and applies the last slider value. Idempotent; must
// run before wmi::shutdown().
void Panel::flush_tasks() noexcept {
    sample_active = false;
    worker.join();
    brightness_task.join();
    if (mode_worker.joinable())
        mode_worker.join();
    if (brightness_model.pending) {
        try {
            const auto last = brightness_model.take();
            write_brightness(brightness_target, *last);
        } catch (...) {}
    }
    brightness_events.reset();
}

Panel::~Panel() {
    stop_windows_toggles();
    flush_tasks();
    if (display_worker.joinable())
        display_worker.join();
    if (brightness_notify)
        UnregisterPowerSettingNotification(brightness_notify);
    audio.Close();
    radios.Close();
    Radios::Shutdown();
}
}
