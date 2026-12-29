#include "settings_internal.hpp"

namespace settings_panel {
namespace detail {

HWND control(HWND h, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int height,
             int id, DWORD ex) {
    if (lstrcmpiW(cls, L"STATIC") == 0 && height <= 30)
        style |= SS_CENTERIMAGE;
    auto c = dark_ui::create_control(
        ex, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(height), h,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!c)
        throw std::runtime_error("System control creation failed, ID=" + std::to_string(id));
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
    gdi_engine::attach_native_control(c, cls, style);
    return c;
}

int selected(unsigned i) {
    return static_cast<int>(SendMessageW(ui.rows[i].selection, CB_GETCURSEL, 0, 0));
}

bool is_switch(unsigned i) {
    return i == 1 || i == 3 || i == 4 || i == 5;
}

void calibration_controls() {
    if (!ui.battery_created)
        return;
    const auto state = ui.shown.calibration;
    const bool ready = ui.active && ui.expanded && !ui.closing && !ui.busy() && ui.available;
    SetWindowTextW(ui.cal_label, state == CalibrationStatus::Active
                                     ? L"Mantén el cargador conectado y evita la suspensión."
                                     : L"Se recomienda mantener conectado el Cargador CA.");
    EnableWindow(ui.cal_start, ready && state == CalibrationStatus::Inactive);
    EnableWindow(ui.cal_cancel, ready && state == CalibrationStatus::Active);

    for (auto c : {ui.cal_note, ui.cal_yes, ui.cal_no})
        if (c)
            ShowWindow(c, ui.expanded && ui.cal_confirm ? SW_SHOW : SW_HIDE);
    if (ui.cal_yes)
        EnableWindow(ui.cal_yes, ready && ui.cal_confirm);
    if (ui.cal_no)
        EnableWindow(ui.cal_no, ui.cal_confirm != 0);
}

void enable_controls() {
    const bool blocked = ui.busy() || ui.closing || !ui.available || !ui.active;
    for (unsigned i = 0; i < settings::count; ++i) {
        auto &row = ui.rows[i];
        const auto &state = ui.shown.state[i];
        const bool known = state.value.has_value();
        ShowWindow(row.selection, known ? SW_SHOW : SW_HIDE);
        EnableWindow(row.selection, known && !blocked && state.writable);
    }
    calibration_controls();
    for (auto c : ui.prefs_buttons)
        if (c)
            EnableWindow(c, !blocked);
}

void populate(int index) {
    for (unsigned i = 0; i < settings::count; ++i) {
        if (index >= 0 && static_cast<unsigned>(index) != i)
            continue;
        const auto &state = ui.shown.state[i];
        auto c = ui.rows[i].selection;
        if (is_switch(i)) {
            SetWindowTextW(c, state.value ? choice_name(i, *state.value) : L"");
            InvalidateRect(c, nullptr, TRUE);
        } else
            SendMessageW(c, CB_SETCURSEL, state.value ? *state.value : -1, 0);
    }
    for (unsigned i = 0; i < ui.values.size(); ++i)
        if (ui.values[i])
            SetWindowTextW(ui.values[i],
                           ui.shown.telemetry[i].empty() ? L"—" : ui.shown.telemetry[i].c_str());
}

void draw_switch(const DRAWITEMSTRUCT &d) {
    const auto v = ui.shown.state[d.CtlID - SELECT].value;
    gdi_engine::paint_host_toggle(d, v.value_or(0) != 0, v.has_value());
}

void start(int index, int requested) {
    if (ui.busy() || ui.closing || !ui.available || (index >= 0 && !ui.active) ||
        ((index == BATTERY_READ || index == CAL_WRITE) && (!ui.active || !ui.expanded)))
        return;
    if (index >= 0) {
        if (index >= static_cast<int>(settings::count))
            return;
        const auto &s = ui.shown.state[static_cast<unsigned>(index)];
        if (!settings::can_apply(static_cast<Field>(index), s.value, requested, false, s.writable))
            return;
    }
    ui.task = index;
    try {
        ui.worker = std::thread(run_work, index, requested, ui.shown);
    } catch (...) {
        ui.task = -1;
        throw;
    }
    if (index >= 0)
        populate(index);
    enable_controls();
    SendMessageW(GetParent(ui.panel), work_started_message, 0, 0);
}

void finish_impl() {
    ui.worker.join();
    const int index = ui.task;
    ui.task = -1;
    ui.shown = std::move(ui.result);
    if (index == INITIAL_READ && !ui.shown.initial_complete)
        ui.initial_started = false;
    if (!ui.closing) {
        populate(index == static_cast<int>(Field::WindowsLock) ? DISPLAY_READ : index);
        if (ui.shown.write_failed)
            ui_status::show(ui.panel, L"No se pudo confirmar el ajuste solicitado.");
        if (index == CAL_WRITE && ui.shown.cal_failed)
            ui_status::show(ui.panel, L"No se pudo confirmar la operación de calibración.");
    }
    if (!ui.closing)
        enable_controls();
}

// always visible
int hardware_extra() {
    return hardware_height + settings::layout::vertical_gap;
}

int extra_height() {
    return hardware_extra() + settings::layout::system_extra(ui.prefs_open, ui.expanded && ui.cal_confirm) +
           settings::layout::vertical_gap + 30;
}

void draw_hardware(const DRAWITEMSTRUCT &d) {
    gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
        hardware_card::paint(item.hDC, item.rcItem, ui.dpi,
                             gdi_engine::control_theme_for_window(item.hwndItem), ui.font, ui.hardware);
    });
}

void update_section_icons() {
    auto battery = dark_ui::action_presentation<dark_ui::PG::ActionBattery>();
    auto prefs = dark_ui::action_presentation<dark_ui::PG::ActionGear>();
    battery.trailing_painter = ui.expanded ? gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronUp>
                                           : gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronDown>;
    prefs.trailing_painter = ui.prefs_open ? gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronUp>
                                           : gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronDown>;
    gdi_engine::set_action_presentation(ui.battery_button, battery);
    gdi_engine::set_action_presentation(ui.prefs_header, prefs);
}

void layout_sections(HWND h) {
    const int offset = hardware_extra();
    const int pref = settings::layout::prefs_top(ui.expanded) + offset;
    auto place = [&](HWND c, int x, int y) {
        SetWindowPos(c, nullptr, px(x), px(y), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    };
    SetWindowPos(ui.hardware_card, nullptr, px(16), px(settings::layout::battery_header_y), px(586),
                 px(hardware_height), SWP_NOZORDER | SWP_NOACTIVATE);
    place(ui.battery_button, 16, settings::layout::battery_header_y + offset);
    if (ui.battery_created && ui.battery_children_offset != offset) {
        const int delta = px(offset) - px(ui.battery_children_offset);
        for (auto c : ui.battery_children) {
            RECT r{};
            GetWindowRect(c, &r);
            MapWindowPoints(nullptr, h, reinterpret_cast<POINT *>(&r), 2);
            SetWindowPos(c, nullptr, r.left, r.top + delta, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        ui.battery_children_offset = offset;
    }
    place(ui.prefs_header, 312, pref);
    const int battery_end = ui.expanded
                                ? settings::layout::expanded_panel_height +
                                      (ui.cal_confirm ? settings::layout::calibration_confirm_height : 0)
                                : settings::layout::battery_header_y + settings::layout::battery_header_height;
    const int prefs_end = settings::layout::prefs_top(false) +
                          settings::layout::prefs_body_end(ui.prefs_open);
    const int update_y = (std::max)(battery_end, prefs_end) +
                         settings::layout::vertical_gap + offset;
    SetWindowPos(ui.windows_update_button, nullptr, px(16), px(update_y), px(586), px(30),
                 SWP_NOZORDER | SWP_NOACTIVATE);
    update_section_icons();
    for (unsigned i = 0; i < 3; ++i) {
        place(ui.prefs_buttons[i], i == 1 ? 315 : 16,
              pref +
                  (i == 2 ? 2 * (30 + settings::layout::vertical_gap) : 30 + settings::layout::vertical_gap));
        ShowWindow(ui.prefs_buttons[i], ui.prefs_open ? SW_SHOW : SW_HIDE);
    }
    SetWindowPos(h, nullptr, 0, 0, px(settings::layout::width),
                 px(settings::layout::panel_height(ui.expanded) + extra_height()),
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(GetParent(h), layout_changed_message, 0, 0);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void toggle_battery(HWND h) {
    if (!ui.expanded)
        make_battery(h);
    ui.cal_confirm = 0;
    ui.expanded = !ui.expanded;
    if (ui.expanded) {
        ui.prefs_open = false;
    }
    for (auto c : ui.battery_children)
        ShowWindow(c, ui.expanded ? SW_SHOW : SW_HIDE);
    enable_controls();
    InvalidateRect(ui.battery_button, nullptr, FALSE);
    layout_sections(h);
    if (ui.expanded) {
        ui.shown.calibration = CalibrationStatus::Unknown;
        ui.shown.telemetry[settings::layout::calibration_index] = calibration_text(ui.shown.calibration);
        populate(BATTERY_READ);
        calibration_controls();
        ui.refresh.request(ui.active);
        maybe_read();
    } else
        ui.refresh.cancel();
}

void make_battery(HWND h) {
    if (ui.battery_created)
        return;
    try {
        ui.battery_children.reserve(5 + 2 * settings::layout::telemetry_count);

        for (unsigned i = 0; i < battery_names.size(); ++i) {
            const int y =
                settings::layout::telemetry_top + static_cast<int>(i % 7) * settings::layout::telemetry_step;
            const int x = i < 7 ? 16 : 315;
            ui.battery_children.push_back(control(h, L"STATIC", battery_names[i], 0, x, y, 176, 20));
            ui.values[i] = control(h, L"STATIC", L"—", SS_RIGHT | SS_ENDELLIPSIS, x + 176, y, 111, 20);
            ui.battery_children.push_back(ui.values[i]);
        }
        auto cal_control = [&](const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w,
                               int height, int id = 0) {
            auto c = control(h, cls, text, style, x, y, w, height, id);
            ui.battery_children.push_back(c);
            return c;
        };
        ui.cal_label = cal_control(L"STATIC", L"Se recomienda mantener conectado el Cargador CA.", 0, 16,
                                   settings::layout::calibration_note_y, 586, 20);
        SendMessageW(ui.cal_label, WM_SETFONT, reinterpret_cast<WPARAM>(ui.help), TRUE);
        if (!gdi_engine::attach_painted_label(ui.cal_label, {true}))
            throw std::runtime_error("Calibration label");
        ui.cal_start = cal_control(L"BUTTON", L"Calibrar batería…", WS_TABSTOP, 16,
                                   settings::layout::calibration_buttons_y, 287, 28, CAL_START);
        ui.cal_cancel = cal_control(L"BUTTON", L"Cancelar calibración…", WS_TABSTOP, 315,
                                    settings::layout::calibration_buttons_y, 287, 28, CAL_CANCEL);
        ui.cal_note = cal_control(L"STATIC", L"", SS_LEFT | SS_NOPREFIX, 16,
                                  settings::layout::calibration_buttons_y + 32, 586, 40);
        ui.cal_yes = cal_control(L"BUTTON", L"Confirmar", WS_TABSTOP, 16,
                                 settings::layout::calibration_buttons_y + 76, 287, 28, CAL_YES);
        ui.cal_no = cal_control(L"BUTTON", L"Cancelar", WS_TABSTOP, 315,
                                settings::layout::calibration_buttons_y + 76, 287, 28, CAL_NO);
        gdi_engine::set_action_presentation(ui.cal_start,
                                            dark_ui::action_presentation<dark_ui::PG::ActionBattery>());
        gdi_engine::set_action_presentation(ui.cal_cancel,
                                            dark_ui::action_presentation<dark_ui::PG::ActionStop>());
        gdi_engine::set_action_presentation(ui.cal_yes,
                                            dark_ui::action_presentation<dark_ui::PG::ActionCheck>());
        gdi_engine::set_action_presentation(ui.cal_no,
                                            dark_ui::action_presentation<dark_ui::PG::ActionCancel>());
        for (auto c : ui.battery_children)
            ShowWindow(c, SW_HIDE);
        ui.battery_created = true;
        ui.battery_children_offset = 0;
    } catch (...) {
        for (auto c : ui.battery_children)
            DestroyWindow(c);
        ui.battery_children.clear();
        ui.values.fill(nullptr);
        ui.cal_label = ui.cal_start = ui.cal_cancel = nullptr;
        throw;
    }
}

void make_ui(HWND h) {
    for (unsigned i : {0u, 2u, 1u, 3u, 4u, 5u}) {
        const bool sw = is_switch(i);
        const int y = i == 0   ? settings::layout::mux_y
                      : i == 2 ? settings::layout::usb_y
                      : i == 1 ? settings::layout::battery_limit_y
                      : i == 3 ? settings::layout::overdrive_y
                      : i == 4 ? settings::layout::post_y
                               : settings::layout::windows_lock_y;
        const int x = (i == 2 || i == 3 || i == 4) ? 312 : 16;
        int label_width = 234;
        if (!sw) {
            auto dc = GetDC(h);
            if (dc) {
                auto old = SelectObject(dc, ui.font);
                SIZE z{};
                GetTextExtentPoint32W(dc, names[i], lstrlenW(names[i]), &z);
                SelectObject(dc, old);
                ReleaseDC(h, dc);
                label_width = MulDiv(z.cx, 96, ui.dpi) + 2;
            } else
                label_width = i == 0 ? 120 : 170;
        }
        control(h, L"STATIC", names[i], 0, x, y, label_width, sw ? 24 : 30);
        auto &row = ui.rows[i];
        if (sw)
            row.selection = control(h, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, x + 250, y + 2, 40, 20,
                                    SELECT + static_cast<int>(i));
        else {
            row.selection =
                control(h, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x + label_width + 6,
                        y, 290 - label_width - 6, 152, SELECT + static_cast<int>(i));
            for (int j = 0; j < (i == 0 ? 3 : 4); ++j)
                SendMessageW(row.selection, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(choice_name(i, j)));
        }
        ShowWindow(row.selection, SW_HIDE);
    }

    try {
        ui.hardware = system_info::read();
    } catch (...) {
        ui.hardware = {};
    }
    ui.hardware_card = control(h, L"STATIC", L"Información del sistema", SS_OWNERDRAW, 16,
                               settings::layout::battery_header_y, 586, hardware_height, HARDWARE_INFO);
    ui.battery_button = control(h, L"BUTTON", L"Batería", WS_TABSTOP, 16, settings::layout::battery_header_y,
                                290, settings::layout::battery_header_height, BATTERY_EXPAND);
    ui.prefs_header = control(h, L"BUTTON", L"Preferencias", WS_TABSTOP, 312, 0, 290, 30, PREFS_EXPAND);
    ui.prefs_buttons[0] =
        control(h, L"BUTTON", L"Exportar configuración", WS_TABSTOP, 16, 0, 287, 30, prefs_export_id);
    ui.prefs_buttons[1] =
        control(h, L"BUTTON", L"Importar configuración", WS_TABSTOP, 315, 0, 287, 30, prefs_import_id);
    ui.prefs_buttons[2] = control(h, L"BUTTON", L"Restaurar valores predeterminados", WS_TABSTOP, 16, 0, 586,
                                  30, prefs_first_id);
    gdi_engine::ActionPresentation update_look;
    update_look.custom_glyph = gdi_engine::Glyph::ShieldCheck;
    update_look.show_text = true;
    update_look.layout.icon_size = 17;
    update_look.layout.padding = 8;
    ui.windows_update_button =
        gdi_engine::create_action_button(h, windows_update, L"Windows Update Hide", update_look);
    if (!ui.windows_update_button)
        throw std::runtime_error("Windows Update action creation failed");
    SendMessageW(ui.windows_update_button, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
    gdi_engine::set_action_presentation(ui.prefs_buttons[0],
                                        dark_ui::action_presentation<dark_ui::PG::ActionExport>());
    gdi_engine::set_action_presentation(ui.prefs_buttons[1],
                                        dark_ui::action_presentation<dark_ui::PG::ActionImport>());
    gdi_engine::set_action_presentation(ui.prefs_buttons[2],
                                        dark_ui::action_presentation<dark_ui::PG::ActionReset>());
    for (auto header : {ui.battery_button, ui.prefs_header})
        SendMessageW(header, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
    ui.ready = true;
    layout_sections(h);
    enable_controls();
}
}
}
