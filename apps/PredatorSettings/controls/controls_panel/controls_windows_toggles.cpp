#include "controls/controls_panel.hpp"

namespace controls_panel {

void Panel::refresh_audio(bool refresh_devices) {
    updating = true;
    if (refresh_devices) {
        auto update = [&](HWND h, const auto &list, int index) {
            SendMessageW(h, CB_RESETCONTENT, 0, 0);
            for (auto &d : list)
                append(h, d.name.c_str());
            select(h, index);
            EnableWindow(h, !list.empty());
        };
        update(output, audio.Devices(), audio.Selected());
        update(input, audio.Inputs(), audio.SelectedInput());
    }
    set(audio_format, audio_display::label(audio.Format()));
    auto v = audio.Read();
    if (GetCapture() != volume)
        slider(volume, v.volume);
    set(volume_value, percent(v.volume));
    set(mute, v.muted ? L"Activar sonido" : L"Silenciar audio");
    state_button(mute, v.muted ? gdi_engine::Glyph::VolumeMute : gdi_engine::Glyph::Volume,
                 v.volume < 0 ? -1
                 : v.muted    ? 1
                              : 0);
    set(mic, v.mic < 0 ? L"Micrófono no disponible"
             : v.mic   ? L"Micrófono activo"
                       : L"Micrófono silenciado");
    state_button(mic, gdi_engine::Glyph::Count, v.mic,
                 v.mic == 0 ? gdi_engine::predator_action_icon<dark_ui::PG::OsdMicMuted>
                            : gdi_engine::predator_action_icon<dark_ui::PG::OsdMicActive>);
    updating = false;
}

void Panel::refresh_night() {
    const int state = windows_toggles::night_state();
    set(night, state < 0 ? L"Luz nocturna no disponible"
               : state   ? L"Desactivar luz nocturna"
                         : L"Activar luz nocturna");
    gdi_engine::ActionPresentation p;
    p.custom_glyph = gdi_engine::Glyph::NightLight;
    p.show_text = false;
    p.layout.icon_size = 18;
    p.layout.padding = 4;
    p.selected = state == 1;
    if (p.selected)
        p.icon_color = dark_ui::dark_mode ? RGB(242, 191, 97) : RGB(160, 101, 0);
    gdi_engine::set_action_presentation(night, p);
    gdi_engine::set_native_enabled(night, state >= 0);
}

void Panel::present_energy(int state) {
    energy_state = state;
    set(energy, state < 0 ? L"Ahorro de energía no disponible"
                : state   ? L"Desactivar ahorro de energía"
                          : L"Activar ahorro de energía");
    gdi_engine::ActionPresentation p;
    p.custom_glyph = gdi_engine::Glyph::Leaf;
    p.show_text = false;
    p.layout.icon_size = 18;
    p.layout.padding = 4;
    p.selected = state == 1;
    if (p.selected)
        p.icon_color = gdi_engine::battery_status_ink(dark_ui::dark_mode);
    gdi_engine::set_action_presentation(energy, p);
    gdi_engine::set_native_enabled(energy, state >= 0 && energy_publish && energy_pending < 0);
}

void Panel::refresh_energy(bool final_check) {
    const int actual = windows_toggles::energy_preference();
    if (energy_pending >= 0 && (energy_saver_model::confirmed(energy_pending, actual) || final_check)) {
        const bool failed = !energy_saver_model::confirmed(energy_pending, actual);
        KillTimer(panel, energy_verify_timer);
        energy_pending = -1;
        energy_verify_due = 0;
        if (failed)
            ui_status::show(parent, L"No se pudo confirmar el cambio de ahorro de energía");
    }
    present_energy(actual);
}

void Panel::toggle_energy() {
    if (energy_pending >= 0)
        return;
    const int desired = energy_saver_model::next(windows_toggles::energy_preference());
    LONG status = 0;
    if (desired < 0 || !energy_publish) {
        refresh_energy();
        ui_status::show(parent, L"Ahorro de energía no disponible");
        return;
    }
    if (!windows_toggles::publish_energy(energy_publish, desired, status)) {
        refresh_energy();
        wchar_t error[96]{};
        swprintf_s(error, 96, L"No se pudo cambiar el ahorro de energía (NTSTATUS 0x%08lX)",
                   static_cast<unsigned long>(status));
        ui_status::show(parent, error);
        return;
    }
    energy_pending = desired;
    energy_verify_due = GetTickCount64() + 1500;
    refresh_energy();
    if (energy_pending >= 0 && !SetTimer(panel, energy_verify_timer, 1500, nullptr))
        refresh_energy(true);
}

void Panel::start_windows_toggles() {
    night_watch.open(panel, night_event_message, generation, HKEY_CURRENT_USER,
                     windows_toggles::state_key);
    refresh_night();
    energy_publish = windows_toggles::energy_writer();
    energy_watch.open(panel, energy_event_message, generation, HKEY_LOCAL_MACHINE,
                      windows_toggles::energy_key);
    energy_notify = RegisterPowerSettingNotification(panel, &windows_toggles::energy_status,
                                                     DEVICE_NOTIFY_WINDOW_HANDLE);
    refresh_energy();
}

void Panel::stop_windows_toggles() {
    night_watch.close();
    energy_watch.close();
    if (panel)
        KillTimer(panel, energy_verify_timer);
    energy_pending = -1;
    energy_verify_due = 0;
    energy_publish = nullptr;
    if (energy_notify) {
        UnregisterPowerSettingNotification(energy_notify);
        energy_notify = nullptr;
    }
}
}
