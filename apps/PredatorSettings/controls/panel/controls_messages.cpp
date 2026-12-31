#include "controls_panel.hpp"
#include "controls/bluetooth/bluetooth_popup.hpp"
#include "controls/wifi/wifi_popup.hpp"

namespace controls_panel {

void Panel::command(int id, int code) {
    if (updating || !shown)
        return;
    if (id == hz_id && code == CBN_DROPDOWN) {
        if (!reopening_frequency) {
            SendMessageW(frequency, CB_SHOWDROPDOWN, FALSE, 0);
            PostMessageW(panel, WM_APP + 113, 0, 0);
        }
        return;
    }
    if (code == BN_CLICKED) {
        if (id == wifi_id) {
            wifi_popup::show(power, font);
            refresh_radios();
        } else if (id == bt_id) {
            // Anchored to the last icon so the wide panel stays inside the window.
            bluetooth_popup::show(power, font);
            refresh_radios();
        } else if (id == mic_id) {
            auto v = audio.Read();
            if (v.mic >= 0 && FAILED(audio.Mic(v.mic == 0)))
                ui_status::show(parent, L"No se pudo cambiar el micrófono");
            refresh_audio(false);
        } else if (id == touch_id)
            toggle_touchpad();
        else if (id == taskbar_id)
            toggle_taskbar();
        else if (id == night_id) {
            if (!windows_toggles::toggle_night())
                ui_status::show(parent, L"No se pudo cambiar la luz nocturna");
            refresh_night();
        } else if (id == energy_id)
            toggle_energy();
        else if (id == power_id)
            power_menu();
        else if (id >= mode_id && id < mode_id + static_cast<int>(modes_model::count))
            apply_mode(static_cast<unsigned>(id - mode_id));
        else if (id == mode_gear_id)
            edit_modes();
        else if (id == mute_id) {
            if (FAILED(audio.Mute(!audio.Read().muted)))
                ui_status::show(parent, L"No se pudo cambiar el audio");
            refresh_audio(false);
        } else if (id == audio_advanced_id) {
            advanced_audio::show(audio_advanced, font);
            audio.RefreshFormat();
            refresh_audio(true);
        } else if (id == devices_id) {
            devices_panel::show(devices, audio, font);
            refresh_audio(true);
        } else if (id == performance_id)
            performance_popup::show(performance, font);
    }
    if (code == CBN_SELCHANGE) {
        int index = -1;
        if (id == project_id) {
            if (SystemActions::SetProjection(selected(projection)) != ERROR_SUCCESS)
                ui_status::show(parent, L"Proyección no disponible");
            display_dirty = true;
        } else if (id == hz_id) {
            index = selected(frequency);
            if (display_dirty) {
                refresh_display();
                return;
            }
            if (index >= 0 && static_cast<size_t>(index) < rates.size())
                refresh_display(false, rates[index]);
            else if (index >= 0 && static_cast<size_t>(index) == rates.size() &&
                     (dynamic_refresh.can_change || dynamic_refresh.enabled))
                refresh_display(false, 0u);
        } else if (id == output_id || id == input_id) {
            auto hr =
                id == output_id ? audio.Select(selected(output)) : audio.SelectInput(selected(input));
            if (FAILED(hr))
                ui_status::show(parent, L"No se pudo seleccionar el dispositivo");
            refresh_audio(true);
        }
    }
}

void Panel::scroll(HWND h, int code) {
    if (!shown || updating)
        return;
    int value = static_cast<int>(SendMessageW(h, TBM_GETPOS, 0, 0));
    if (h == volume) {
        set(volume_value, percent(value));
        if (FAILED(audio.Volume(value)))
            refresh_audio(false);
    } else if (h == bright && brightness_ready) {
        set(bright_value, percent(value));
        if (code == TB_THUMBTRACK || code == TB_ENDTRACK || code == TB_THUMBPOSITION ||
            code == TB_LINEUP || code == TB_LINEDOWN || code == TB_PAGEUP || code == TB_PAGEDOWN ||
            code == TB_TOP || code == TB_BOTTOM) {
            if (brightness_model.submit(static_cast<unsigned>(value)))
                request_brightness();
        }
    }
}

LRESULT CALLBACK Panel::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto c = reinterpret_cast<CREATESTRUCTW *>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(c->lpCreateParams));
    }
    auto self = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (!self)
        return DefWindowProcW(h, m, w, l);
    try {
        switch (m) {
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);
        case WM_PAINT: {
            gdi_engine::PaintScope ps(h);
            gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) {
                auto p = [&](int n) { return self->px(n); };
                auto theme = gdi_engine::theme_for_window(h);
                auto rect = [&](int a, int b, int c, int d) { return RECT{p(a), p(b), p(c), p(d)}; };
                for (RECT r : {rect(16, 0, 602, 100), rect(16, card_top, 305, card_bottom),
                               rect(313, card_top, 602, card_bottom)})
                    gdi_engine::DrawContext(dc, self->dpi, theme).panel(r, 8);
                auto glyph = [&](int x, int y, gdi_engine::Glyph g, COLORREF color = CLR_INVALID) {
                    gdi_engine::draw(dc, p(x), p(y), p(16), g, color == CLR_INVALID ? theme.text : color,
                                     theme.surface);
                };
                auto pred = [&](int x, int y, dark_ui::PG g, COLORREF color = CLR_INVALID) {
                    gdi_engine::draw_predator(dc, p(x), p(y), p(16), g,
                                              color == CLR_INVALID ? theme.text : color, theme.surface);
                };
                const auto green = gdi_engine::battery_status_ink(dark_ui::dark_mode);
                const unsigned level = self->battery_level;
                const COLORREF ink = level > 100   ? theme.muted
                                     : level <= 15 ? (dark_ui::dark_mode ? RGB(240, 110, 110) : RGB(196, 43, 28))
                                     : level <= 30 ? (dark_ui::dark_mode ? RGB(242, 191, 97) : RGB(160, 101, 0))
                                                   : green;
                gdi_engine::draw_predator(dc, p(56), p(39), p(32), dark_ui::PG::ExtraBatteryLevel, ink,
                                          theme.surface, level);
                if (self->battery_charging) {
                    // draw_predator recibe el centro (56, 39): el rayo va centrado sobre el cuerpo.
                    const POINT bolt[] = {{p(55), p(28)}, {p(48), p(40)}, {p(54), p(40)}, {p(51), p(50)},
                                          {p(62), p(36)}, {p(56), p(36)}};
                    const auto old_brush = SelectObject(dc, GetStockObject(DC_BRUSH));
                    const auto old_pen = SelectObject(dc, GetStockObject(DC_PEN));
                    SetDCBrushColor(dc, theme.surface);
                    SetDCPenColor(dc, ink);
                    Polygon(dc, bolt, 6);
                    SelectObject(dc, old_pen);
                    SelectObject(dc, old_brush);
                }
                pred(34, 82, self->source_icon, theme.muted);
                pred(37, card_top + 18, dark_ui::PG::ModuleLighting);
                pred(37, slider_y + 13, dark_ui::PG::ModuleLighting, theme.muted);
                pred(282, slider_y + 13, dark_ui::PG::ModuleLighting);
                gdi_engine::draw_ui_glyph(dc, p(335), p(card_top + 18), p(16), gdi_engine::Glyph::Volume,
                                          theme.text, theme.surface);
                glyph(37, combo_y + 15, gdi_engine::Glyph::System);
                glyph(335, combo_y + 15, gdi_engine::Glyph::Headphones);
                pred(335, combo2_y + 15, dark_ui::PG::OsdMicActive);
            });
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            auto child = reinterpret_cast<HWND>(l);
            auto dc = reinterpret_cast<HDC>(w);
            auto theme = gdi_engine::theme_for_window(h);
            COLORREF ink = CLR_INVALID;
            if (child == self->battery_flow || child == self->battery_detail ||
                child == self->battery_rate || child == self->battery_time || child == self->audio_format)
                ink = theme.muted;
            // El rótulo "Modos" va sobre el fondo de la ventana, no sobre una tarjeta.
            return gdi_engine::native_control_colors(
                m, dc, child, child == self->mode_label ? theme.background : theme.surface, ink);
        }
        case WM_CTLCOLORBTN:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            return dark_ui::colors(m, w, l);
        case WM_DRAWITEM: {
            const auto item = reinterpret_cast<const DRAWITEMSTRUCT *>(l);
            if (item->CtlID == module_id) {
                self->draw_module_state(*item);
                return TRUE;
            }
            break;
        }
        case WM_COMMAND:
            self->command(LOWORD(w), HIWORD(w));
            return 0;
        case WM_CONTEXTMENU: {
            // Left click opens the panel; right click (or the menu key) switches the radio.
            // En el botón de la barra de tareas alterna entre barra gruesa y delgada.
            const auto control = reinterpret_cast<HWND>(w);
            if (self->shown && (control == self->wifi || control == self->bt)) {
                self->radios.Toggle(control == self->bt);
                self->refresh_radios();
                return 0;
            }
            if (self->shown && control == self->taskbar) {
                self->toggle_taskbar_size();
                return 0;
            }
            break;
        }
        case WM_HSCROLL:
            self->scroll(reinterpret_cast<HWND>(l), LOWORD(w));
            return 0;
        case WM_TIMER:
            if (w == 1) {
                self->request();
                self->refresh_radios();
                if (!FindWindowW(predator_ipc::hotkeys_window, nullptr)) {
                    self->refresh_audio(false);
                    self->touch_pending = false;
                    self->touch_state(0);
                }
            } else if (w == touch_verify_timer) {
                if (self->shown)
                    self->verify_touchpad();
            } else if (w == energy_verify_timer) {
                if (self->shown && self->energy_pending >= 0 &&
                    GetTickCount64() >= self->energy_verify_due)
                    self->refresh_energy(true);
            }
            return 0;
        case WM_APP + 113:
            if (self->shown)
                self->refresh_display();
            return 0;
        case display_done:
            self->finish_display(w);
            return 0;
        case mode_done:
            self->finish_mode();
            return 0;
        case brightness_done:
            self->finish_brightness(w);
            return 0;
        case brightness_event_message:
            if (self->shown && w == self->generation)
                self->brightness_event(static_cast<unsigned>(l));
            return 0;
        case initialize_message:
            if (self->shown && w == self->generation)
                self->initialize();
            return 0;
        case night_event_message:
            if (self->shown && w == self->generation) {
                if (!self->night_watch.arm())
                    self->night_watch.close();
                self->refresh_night();
            }
            return 0;
        case energy_event_message:
            if (self->shown && w == self->generation) {
                if (!self->energy_watch.arm())
                    self->energy_watch.close();
                self->refresh_energy();
            }
            return 0;
        case WM_POWERBROADCAST:
            if (w == PBT_POWERSETTINGCHANGE && l) {
                auto setting = reinterpret_cast<const POWERBROADCAST_SETTING *>(l);
                if (self->shown && self->energy_notify &&
                    IsEqualGUID(setting->PowerSetting, windows_toggles::energy_status) &&
                    setting->DataLength == sizeof(DWORD)) {
                    self->refresh_energy();
                }
                if (self->brightness_notify &&
                    IsEqualGUID(setting->PowerSetting, brightness_event_guid)) {
                    DWORD value = 101;
                    if (setting->DataLength == sizeof(DWORD))
                        std::memcpy(&value, setting->Data, sizeof(value));
                    else if (setting->DataLength == 1)
                        value = setting->Data[0];
                    self->brightness_event(value);
                }
            }
            return TRUE;
        case audio_message:
            if (self->shown && w == self->generation) {
                if (l == 1)
                    self->audio.RefreshDevices();
                else if (l == 2)
                    self->audio.RefreshFormat();
                self->refresh_audio(l == 1);
            }
            return 0;
        case radio_message:
            if (self->shown && w == self->generation) {
                self->refresh_radios();
                if (FAILED(self->radios.Error()))
                    ui_status::show(self->parent, L"Radio no disponible");
            }
            return 0;

        case sample_message:
            if (w == self->generation && self->shown)
                self->apply_sample();
            else {
                if (self->worker.joinable())
                    self->worker.join();
                if (self->shown)
                    self->request(true);
            }
            return 0;
        }
    } catch (...) {
        ui_status::show(self->parent, L"Control no disponible");
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
}
