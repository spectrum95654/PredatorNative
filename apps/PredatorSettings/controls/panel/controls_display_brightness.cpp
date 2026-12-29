#include "controls_panel.hpp"
#include "controls/bluetooth/bluetooth_popup.hpp"
#include "controls/wifi/wifi_popup.hpp"

namespace controls_panel {

void Panel::refresh_radios() {
    auto update = [&](HWND h, bool bluetooth) {
        int state = radios.Read(bluetooth);
        std::wstring text = bluetooth ? L"Bluetooth" : L"Wi-Fi";
        text += state == 1      ? L" activado"
                : state == 0    ? L" desactivado"
                : radios.Busy() ? L" consultando"
                                : L" no disponible";
        set(h, text);
        std::wstring tip = text;
        if (state == 1) {
            const auto detail = bluetooth ? bluetooth_popup::summary() : wifi_popup::summary();
            if (!detail.empty())
                tip = (bluetooth ? L"Bluetooth: " : L"Wi-Fi: ") + detail;
        }
        if (state >= 0)
            tip += state ? L" · clic derecho: apagar" : L" · clic derecho: encender";
        gdi_engine::set_gdi_engine_tooltip(h, tip.c_str());
        state_button(h,
                     bluetooth
                         ? (state == 0 ? gdi_engine::Glyph::BluetoothOff : gdi_engine::Glyph::Bluetooth)
                         : (state == 0 ? gdi_engine::Glyph::WifiOff : gdi_engine::Glyph::Wifi),
                     state);
        if (radios.Busy())
            EnableWindow(h, FALSE);
    };
    update(wifi, false);
    update(bt, true);
}

Panel::DisplayResult Panel::read_display() {
    DisplayResult result;
    DISPLAY_DEVICEW dev{};
    dev.cb = sizeof(dev);
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dev, 0); ++i) {
        if (dev.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) {
            result.name = dev.DeviceName;
            break;
        }
        dev.cb = sizeof(dev);
    }
    if (result.name.empty())
        return result;
    DEVMODEW current{};
    current.dmSize = sizeof(current);
    if (!EnumDisplaySettingsW(result.name.c_str(), ENUM_CURRENT_SETTINGS, &current))
        return result;
    result.current = current.dmDisplayFrequency;
    std::set<unsigned> unique;
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    for (DWORD i = 0; EnumDisplaySettingsW(result.name.c_str(), i, &mode); ++i) {
        if (mode.dmPelsWidth == current.dmPelsWidth && mode.dmPelsHeight == current.dmPelsHeight &&
            mode.dmBitsPerPel == current.dmBitsPerPel && mode.dmDisplayFrequency > 1)
            unique.insert(mode.dmDisplayFrequency);
        mode.dmSize = sizeof(mode);
    }
    result.rates.assign(unique.begin(), unique.end());
    result.drr = SystemActions::ReadDynamicRefresh(result.name.c_str());
    return result;
}

void Panel::display_loading(bool on) {
    gdi_engine::ActionPresentation p;
    p.show_icon = false;
    p.loading = on;
    p.show_text = true;
    gdi_engine::set_action_presentation(frequency_loading, p);
    gdi_engine::set_native_visible(frequency, !on);
    gdi_engine::set_native_visible(frequency_loading, on);
}

void Panel::refresh_display(bool reopen, std::optional<unsigned> change) {
    if (display_busy || display_worker.joinable() || !shown)
        return;
    display_busy = true;
    reopen_after_read = reopen;
    display_dirty = false;
    display_loading(true);
    auto target = panel;
    auto serial = generation;
    auto name = display_name;
    auto old_drr = dynamic_refresh;
    try {
        display_worker = std::thread([this, target, serial, name, old_drr, change] {
            DisplayResult result;
            bool failed = false;
            try {
                if (change) {
                    if (*change == 0) {
                        failed = SystemActions::SetDynamicRefresh(name.c_str(), true) != ERROR_SUCCESS;
                    } else {
                        if (old_drr.enabled)
                            failed =
                                SystemActions::SetDynamicRefresh(name.c_str(), false) != ERROR_SUCCESS;
                        if (!failed) {
                            DEVMODEW mode{};
                            mode.dmSize = sizeof(mode);
                            if (!EnumDisplaySettingsW(name.c_str(), ENUM_CURRENT_SETTINGS, &mode))
                                failed = true;
                            else {
                                mode.dmFields = DM_DISPLAYFREQUENCY;
                                mode.dmDisplayFrequency = *change;
                                failed = ChangeDisplaySettingsExW(name.c_str(), &mode, nullptr, CDS_TEST,
                                                                  nullptr) != DISP_CHANGE_SUCCESSFUL ||
                                         ChangeDisplaySettingsExW(name.c_str(), &mode, nullptr,
                                                                  CDS_UPDATEREGISTRY,
                                                                  nullptr) != DISP_CHANGE_SUCCESSFUL;
                            }
                        }
                    }
                }
                result = read_display();
            } catch (...) {
                failed = true;
            }
            result.failed = failed;
            display_result = std::move(result);
            PostMessageW(target, display_done, serial, 0);
        });
    } catch (...) {
        display_busy = false;
        display_loading(false);
        throw;
    }
}

void Panel::finish_display(WPARAM serial) {
    if (display_worker.joinable())
        display_worker.join();
    display_busy = false;
    display_loading(false);
    if (!shown || serial != generation)
        return;
    display_dirty = false;
    auto result = std::move(display_result);
    rates = std::move(result.rates);
    display_name = std::move(result.name);
    dynamic_refresh = result.drr;
    updating = true;
    SendMessageW(frequency, CB_RESETCONTENT, 0, 0);
    int selected_index = -1;
    for (unsigned n : rates) {
        if (n == result.current)
            selected_index = static_cast<int>(SendMessageW(frequency, CB_GETCOUNT, 0, 0));
        append(frequency, (L"Frecuencia · " + std::to_wstring(n) + L" Hz").c_str());
    }
    if (dynamic_refresh.can_change || dynamic_refresh.enabled) {
        if (dynamic_refresh.enabled)
            selected_index = static_cast<int>(rates.size());
        append(frequency, L"Frecuencia dinámica (DRR)");
    }
    if (rates.empty() && !(dynamic_refresh.can_change || dynamic_refresh.enabled)) {
        append(frequency, L"Frecuencias no disponibles");
        selected_index = 0;
    }
    select(frequency, selected_index);
    updating = false;
    if (result.failed)
        ui_status::show(parent, L"No se pudo confirmar la frecuencia");
    if (reopen_after_read && (!rates.empty() || dynamic_refresh.enabled || dynamic_refresh.can_change)) {
        reopening_frequency = true;
        SendMessageW(frequency, CB_SHOWDROPDOWN, TRUE, 0);
        reopening_frequency = false;
    }
}

void Panel::request_brightness(bool read) {
    if (read && shown)
        brightness_read_pending = true;
    if (brightness_task.joinable() ||
        (!brightness_model.pending && (!shown || !brightness_read_pending)))
        return;
    auto requested = brightness_model.take();
    if (!requested)
        brightness_read_pending = false;
    auto target = panel;
    auto serial = generation;
    auto monitor = brightness_target;
    DWORD delay = 0;
    if (requested) {
        const auto now = GetTickCount64();
        if (next_brightness_write > now)
            delay = static_cast<DWORD>(next_brightness_write - now);
        next_brightness_write = now + delay + 50;
    }
    try {
        brightness_task = predator::wmi::post(predator::wmi::TaskQueue::Brightness, [this, requested, target,
                                                                                serial, delay, monitor] {
            int result = -1;
            BrightnessTarget discovery;
            try {
                if (delay)
                    Sleep(delay);
                if (requested)
                    result = write_brightness(monitor, *requested);
                else {
                    discovery = discover_brightness();
                    result = discovery.current;
                }
            } catch (const std::exception &e) {
                OutputDebugStringA(e.what());
            } catch (...) {}
            brightness_discovery = std::move(discovery);
            brightness_result = result;
            brightness_write = requested.has_value();
            PostMessageW(target, brightness_done, serial, 0);
        });
    } catch (...) {
        if (requested)
            brightness_model.pending = requested;
        else
            brightness_read_pending = shown;
        OutputDebugStringW(L"Brightness task submission failed\n");
    }
}

void Panel::brightness_event(unsigned value) {
    if (!shown || !brightness_ready ||
        !brightness_model.accept_event(value, brightness_task.joinable(), GetCapture() == bright,
                                       GetTickCount64()))
        return;
    brightness_model.observed(value);
    show_brightness(static_cast<int>(value));
}

void Panel::finish_brightness(WPARAM serial) {
    if (brightness_task.joinable())
        brightness_task.join();
    if (brightness_write)
        brightness_model.completed(GetTickCount64());
    if (shown && serial == generation) {
        if (!brightness_write) {
            brightness_target = std::move(brightness_discovery);
            if (brightness_result >= 0 && !brightness_target.path.empty()) {
                brightness_ready = true;
                brightness_model.observed(static_cast<unsigned>(brightness_result));
                show_brightness(brightness_result);
                if (!brightness_event_attempted) {
                    brightness_event_attempted = true;
                    try {
                        brightness_events = std::make_unique<BrightnessEvents>(
                            panel, generation, brightness_target.instance);
                    } catch (const std::exception &e) {
                        OutputDebugStringA(e.what());
                    } catch (...) {}
                    // Only one event source. Use the power notification as a fallback, not a second read trigger.
                    if (!brightness_events)
                        brightness_notify = RegisterPowerSettingNotification(
                            panel, &brightness_event_guid, DEVICE_NOTIFY_WINDOW_HANDLE);
                }
            } else {
                brightness_ready = false;
                show_brightness(-1);
            }
        } else if (brightness_result >= 0) {
            if (brightness_ready && !brightness_read_pending && !brightness_model.pending &&
                GetCapture() != bright) {
                brightness_model.observed(static_cast<unsigned>(brightness_result));
                show_brightness(brightness_result);
            }
        }
        // A failed write is diagnostic-only: no header warning, rollback, retry or verification query.
    }
    request_brightness();
}
}
