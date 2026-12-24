// Mensajes de la ventana principal.
#include "app.hpp"

namespace app {
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    try {
        LRESULT frame_result{};
        if (gdi_engine::window_frame_message(h, msg, w, l, frame_result))
            return frame_result;
        switch (msg) {
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            return dark_ui::colors(msg, w, l);
        case WM_CREATE:
            make_ui(h);
            return 0;
        case ui_status::context_message: {
            auto text = reinterpret_cast<const wchar_t *>(l);
            ui.header_context = text ? text : L"";
            if (ui.header_notice.empty())
                ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
            return 0;
        }
        case ui_status::message: {
            auto text = reinterpret_cast<const wchar_t *>(l);
            auto kind = gdi_engine::NoticeKind::Info;
            std::wstring_view v = text ? text : L"";
            if (v.find(L"Error") != v.npos)
                kind = gdi_engine::NoticeKind::Error;
            else if (v.find(L"No se") != v.npos || v.find(L"sin confirmar") != v.npos ||
                     v.find(L"no confirmado") != v.npos || v.find(L"no aplicad") != v.npos)
                kind = gdi_engine::NoticeKind::Warning;
            else if (v.find(L"aplicad") != v.npos || v.find(L"guardad") != v.npos)
                kind = gdi_engine::NoticeKind::Success;
            auto rank = [](auto k) {
                return k == gdi_engine::NoticeKind::Error     ? 3
                       : k == gdi_engine::NoticeKind::Warning ? 2
                       : k == gdi_engine::NoticeKind::Success ? 1
                                                              : 0;
            };
            if (!v.empty() && !ui.header_notice.empty() && rank(kind) < rank(ui.header_notice_kind))
                return 0;
            KillTimer(h, HEADER_NOTICE_TICK);
            ui.header_notice = v;
            ui.header_notice_kind = kind;
            if (v.empty())
                ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
            else {
                ui.header.set_status(kind, ui.header_notice.c_str());
                SetTimer(h, HEADER_NOTICE_TICK, 4500, nullptr);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);

        case WM_ACTIVATE:
            if (LOWORD(w) != WA_INACTIVE)
                ui.activation_armed = true;
            else
                queue_focus_close(h);
            break;
        case focus_close_message:
            ui.focus_close_pending = false;
            if (close_on_focus_loss() && GetAncestor(GetForegroundWindow(), GA_ROOTOWNER) != h)
                SendMessageW(h, WM_CLOSE, 0, 0);
            return 0;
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
        case WM_ACTIVATEAPP:
            if (!w)
                queue_focus_close(h);
            break;
        case WM_SYSKEYDOWN:
            if (w == VK_F4 && (l & (1L << 29))) {
                PostMessageW(h, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        case WM_SYSCOMMAND:
            if ((w & 0xfff0) == SC_MOVE || (w & 0xfff0) == SC_SIZE)
                return 0;
            if ((w & 0xfff0) == SC_MINIMIZE) {
                PostMessageW(h, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        case WM_PAINT:
            if (ui.hotkeys_page) {
                gdi_engine::PaintScope ps(h);
                gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) { ui.hotkeys.paint(dc); });
                return 0;
            }
            break;
        case predator_ipc::thermal_state_message: {
            const bool running = thermal_panel::active();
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
                    exit_thermal_mode(h, target, true);
                } else
                    ui_status::show(h, L"Control térmico detenido sin confirmación de AUTO");
            }
            return 0;
        }
        case hotkeys_host::profile_error_message:
            ui_status::show(h, L"Perfil no confirmado");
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
            if (!ui.close_pending)
                ui.hotkeys.refresh();
            return 0;
        case WM_VSCROLL:
            if (!l && ui.hardware_page) {
                SCROLLINFO si{sizeof(si), SIF_TRACKPOS};
                GetScrollInfo(h, SB_VERT, &si);
                int pos = ui.system_scroll;
                switch (LOWORD(w)) {
                case SB_LINEUP:
                    pos -= px(24);
                    break;
                case SB_LINEDOWN:
                    pos += px(24);
                    break;
                case SB_PAGEUP:
                    pos -= ui.system_viewport;
                    break;
                case SB_PAGEDOWN:
                    pos += ui.system_viewport;
                    break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION:
                    pos = si.nTrackPos;
                    break;
                case SB_TOP:
                    pos = 0;
                    break;
                case SB_BOTTOM:
                    pos = ui.system_content;
                    break;
                default:
                    return 0;
                }
                scroll_system(h, pos);
                return 0;
            }
            break;
        case WM_MOUSEWHEEL:
            if (ui.hardware_page && ui.system_content > ui.system_viewport) {
                scroll_system(h, ui.system_scroll - MulDiv(GET_WHEEL_DELTA_WPARAM(w), px(72), WHEEL_DELTA));
                return 0;
            }
            break;
        case WM_DISPLAYCHANGE:
            ui.controls.display_dirty = true;
            [[fallthrough]];
        case WM_EXITSIZEMOVE:
            if (ui.ready)
                fit_window(h);
            break;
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
            break;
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
            break;
        case WM_POWERBROADCAST: {
            if (w == PBT_APMSUSPEND) {
                PostMessageW(h, WM_CLOSE, 0, 0);
                return TRUE;
            }
            bool refresh =
                w == PBT_APMPOWERSTATUSCHANGE || w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND;
            if (w == PBT_POWERSETTINGCHANGE && l) {
                const auto *data = reinterpret_cast<const POWERBROADCAST_SETTING *>(l);
                refresh = IsEqualGUID(data->PowerSetting, acdc_source) ||
                          IsEqualGUID(data->PowerSetting, battery_percent);
            }
            if (refresh && ui.controls_page)
                ui.controls.request();
            if (refresh && ui.hotkeys_page && !ui.close_pending)
                ui.hotkeys.refresh();
            if (refresh && battery_visible()) {
                // One shot: give the battery driver time to publish the changed state.
                if (!SetTimer(h, BATTERY_DEBOUNCE, 500, nullptr))
                    settings_panel::refresh_battery();
            }
            return TRUE;
        }
        case settings_panel::layout_changed_message:
            if (ui.controls_page || ui.hardware_page || ui.hotkeys_page || ui.thermal_page) {
                ui.system_scroll = 0;
                fit_window(h);
            }
            sync_battery_events(h);
            return 0;
        case settings_panel::work_started_message:
            KillTimer(h, RGB_DEBOUNCE);
            timer_display();
            return 0;
        case WM_TIMECHANGE:
            refresh_header_clock(h);
            return 0;
        case WM_TIMER:
            if (w == HEADER_CLOCK_TICK) {
                refresh_header_clock(h);
                return 0;
            }
            if (w == HEADER_NOTICE_TICK) {
                KillTimer(h, HEADER_NOTICE_TICK);
                ui.header_notice.clear();
                ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
                return 0;
            }
            if (w == BRIGHTNESS_TICK) {
                if (ui.ready && rgb_visible() && ui.page == 0 && !ui.close_pending && IsWindowVisible(h) &&
                    !IsIconic(h) && !ui.busy() && !ui.edits.pending() && !GetCapture() &&
                    GetFocus() != ui.keyboard.brightness_value) {
                    ui.brightness_pending = true;
                    sync_settings();
                }
                return 0;
            }
            if (w == COOLING_TICK) {
                if (!ui.cooling_due)
                    return 0;
                const auto now = GetTickCount64();
                if (now < ui.cooling_due)
                    return 0;
                KillTimer(h, COOLING_TICK);
                ui.cooling_due = 0;
                if (cooling_visible(h)) {
                    if (ui.busy() || ui.edits.pending())
                        arm_cooling(h);
                    else
                        pump_cooling(h);
                }
                return 0;
            }
            if (w == RGB_DEBOUNCE) {
                flush_rgb(h);
                return 0;
            }
            if (w == BATTERY_DEBOUNCE) {
                KillTimer(h, BATTERY_DEBOUNCE);
                if (battery_visible())
                    settings_panel::refresh_battery();
                return 0;
            }
            break;
        case WM_APP + 183:
            if (ui.thermal && ui.thermal_page) {
                ui.thermal->update_hint(thermal_panel::active());
                InvalidateRect(ui.thermal->graph, nullptr, FALSE);
            }
            return 0;
        case WM_NOTIFY: {
            if (!ui.ready || ui.updating || ui.close_pending)
                break;
            auto header = reinterpret_cast<NMHDR *>(l);
            if (header && header->hwndFrom == ui.devices && header->code == TCN_SELCHANGE) {
                int page = TabCtrl_GetCurSel(ui.devices);
                if (page >= 0 && page < 3)
                    show_page(h, 0, page);
                return 0;
            }
            if (header && header->hwndFrom == ui.cooling.modes && header->code == TCN_SELCHANGE) {
                select_cooling_mode(h);
                return 0;
            }
            break;
        }
        case WM_HSCROLL: {
            auto slider = reinterpret_cast<HWND>(l);
            if (slider == ui.cooling.sliders[0] || slider == ui.cooling.sliders[1]) {
                const auto code = LOWORD(w);
                queue_cooling(h, ui.cooling.request_speed(slider, false,
                                                          code == TB_ENDTRACK || code == TB_THUMBPOSITION ||
                                                              code == TB_LINEUP || code == TB_LINEDOWN ||
                                                              code == TB_PAGEUP || code == TB_PAGEDOWN ||
                                                              code == TB_TOP || code == TB_BOTTOM));
                return 0;
            }
            int page = slider_page(slider);
            if (ui.ready && !ui.updating && !ui.close_pending && page >= 0 && IsWindowEnabled(slider)) {
                auto &r = page == 0 ? ui.keyboard : ui.aux[page - 1];
                bool speed = slider == r.speed;
                auto &last = speed ? r.last_speed : r.last_brightness;
                int next = slider_pos(slider);
                if (next != last) {
                    last = next;
                    set_num(speed ? r.speed_value : r.brightness_value, static_cast<unsigned>(next));
                    queue_rgb(h, page, !speed);
                    if (ui.rgb_preview)
                        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
                }
            }
            return 0;
        }
        case WM_DRAWITEM: {
            auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
            int id = static_cast<int>(d.CtlID);
            if (id >= MODULE && id < MODULE + 6) {
                draw_module(d);
                return TRUE;
            }
            if (ui.hotkeys.draw(d))
                return TRUE;
            if (id == TIMER_SWITCH) {
                draw_timer(d);
                return TRUE;
            }
            if (id == RGB_POWER) {
                gdi_engine::paint_host_toggle(d, !ui.saved.muted);
                return TRUE;
            }
            if (id == RGB_PREVIEW) {
                draw_rgb_preview(d);
                return TRUE;
            }
            if (id >= PICK_ZONE && id < PICK_ZONE + 4) {
                draw_color(d, ui.zone_color[id - PICK_ZONE]);
                return TRUE;
            }
            if (id >= PICK_AUX && id < PICK_AUX + 2) {
                draw_color(d, ui.aux[id - PICK_AUX].color);
                return TRUE;
            }
            break;
        }

        case WM_CLOSE:
            if (ui.close_pending)
                return 0;
            {
                auto focused = GetFocus();
                try {
                    commit_number(h, focused);
                    commit_color(h, focused, true);
                    queue_cooling(h, ui.cooling.request_speed(focused, true, true));
                } catch (...) { /* Invalid or unscheduled input must not prevent dismissal. */
                }
                close_picker(h, false, false);
            }
            KillTimer(h, BRIGHTNESS_TICK);
            ui.close_pending = true;
            ui.controls.show(false);
            ui.hotkeys.close();
            stop_cooling(h);
            settings_panel::begin_close();
            stop_battery_events(h);
            KillTimer(h, RGB_DEBOUNCE);
            EnableWindow(h, FALSE);
            ShowWindow(h, SW_HIDE);
            finish_close(h);
            return 0;
        case WM_SETTINGCHANGE:
            // El tema cambió desde Windows.
            if (ui.ready && !ui.close_pending && l &&
                wcscmp(reinterpret_cast<const wchar_t *>(l), L"ImmersiveColorSet") == 0) {
                if (auto dark = windows_theme::read_dark())
                    apply_theme(h, *dark);
            }
            break;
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
            break;
        }
        case WM_DESTROY:
            KillTimer(h, HEADER_CLOCK_TICK);
            KillTimer(h, HEADER_NOTICE_TICK);
            KillTimer(h, BRIGHTNESS_TICK);
            ui.controls.show(false);
            ui.hotkeys.close();
            stop_cooling(h);
            ui.ready = false;
            ui.close_pending = true;
            stop_battery_events(h);
            KillTimer(h, RGB_DEBOUNCE);
            PostQuitMessage(0);
            return 0;
        }
    } catch (const std::exception &) {
        if (msg == WM_CREATE)
            return -1;
        if (ui.close_pending) {
            DestroyWindow(h);
            return 0;
        }
        ui_status::show(h, L"No se pudo completar la operación");
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
} // namespace app
