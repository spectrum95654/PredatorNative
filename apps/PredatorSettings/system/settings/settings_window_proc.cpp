#include "settings_internal.hpp"

namespace settings_panel {
namespace detail {

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    try {
        switch (msg) {
        case WM_CREATE:
            make_ui(h);
            return 0;
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            return dark_ui::colors(msg, w, l);
        case WM_COMMAND: {
            if (ui.ready && !ui.closing && ui.active) {
                int id = LOWORD(w);
                if (id == PREFS_EXPAND && HIWORD(w) == BN_CLICKED) {
                    ui.prefs_open = !ui.prefs_open;
                    if (ui.prefs_open) {
                        ui.cal_confirm = 0;
                        if (ui.expanded) {
                            ui.expanded = false;
                            ui.refresh.cancel();
                            for (auto c : ui.battery_children)
                                ShowWindow(c, SW_HIDE);
                            InvalidateRect(ui.battery_button, nullptr, FALSE);
                        }
                    }
                    layout_sections(h);
                    enable_controls();
                    return 0;
                }
                if ((id == prefs_export_id || id == prefs_import_id) && HIWORD(w) == BN_CLICKED &&
                    ui.prefs_open && !ui.busy() && ui.available)
                    return SendMessageW(GetParent(h), msg, w, l);
                if (id == prefs_first_id && HIWORD(w) == BN_CLICKED && ui.prefs_open && !ui.busy() &&
                    ui.available) {
                    ui.prefs_open = false;
                    layout_sections(h);
                    return SendMessageW(GetParent(h), msg, w, l);
                }
            }
            if (LOWORD(w) == windows_update && HIWORD(w) == BN_CLICKED &&
                reinterpret_cast<HWND>(l) == ui.windows_update_button && ui.ready && !ui.closing && ui.active) {
                windows_update_popup::show(ui.windows_update_button, ui.font);
                return 0;
            }
            if (LOWORD(w) == timer_switch_id)
                return SendMessageW(GetParent(h), msg, w, l);
            if (LOWORD(w) == BATTERY_EXPAND && HIWORD(w) == BN_CLICKED && ui.ready && !ui.closing &&
                ui.active && reinterpret_cast<HWND>(l) == ui.battery_button) {
                toggle_battery(h);
                return 0;
            }
            if (!ui.ready || ui.closing || ui.busy() || !ui.available || !ui.active)
                return 0;
            const int id = LOWORD(w), code = HIWORD(w);
            auto source = reinterpret_cast<HWND>(l);
            if (ui.expanded && ui.battery_created && code == BN_CLICKED && source &&
                IsWindowEnabled(source)) {
                if ((id == CAL_START && source == ui.cal_start &&
                     ui.shown.calibration == CalibrationStatus::Inactive) ||
                    (id == CAL_CANCEL && source == ui.cal_cancel &&
                     ui.shown.calibration == CalibrationStatus::Active)) {
                    if (id == CAL_START) {
                        if (calibration_dialog::confirm(ui.cal_start, ui.font) && ui.active && !ui.closing &&
                            ui.expanded && ui.shown.calibration == CalibrationStatus::Inactive)
                            start(CAL_WRITE, 1);
                        return 0;
                    }
                    ui.cal_confirm = 2;
                    SetWindowTextW(ui.cal_note, L"¿Cancelar la calibración en curso?");
                    calibration_controls();
                    layout_sections(h);
                    return 0;
                }
                if (id == CAL_NO) {
                    ui.cal_confirm = 0;
                    calibration_controls();
                    layout_sections(h);
                    return 0;
                }
                if (id == CAL_YES && ui.cal_confirm) {
                    const int action = ui.cal_confirm;
                    ui.cal_confirm = 0;
                    calibration_controls();
                    layout_sections(h);
                    if (action == 2) {
                        if (ui.shown.calibration == CalibrationStatus::Active)
                            start(CAL_WRITE, 0);
                        else
                            ui_status::show(h, L"La calibración ya no está activa");
                        return 0;
                    }
                    return 0;
                }
            }
            if (id >= SELECT && id < SELECT + static_cast<int>(settings::count) &&
                source == ui.rows[id - SELECT].selection && IsWindowEnabled(source)) {
                const unsigned i = id - SELECT;
                if (is_switch(i) && code == BN_CLICKED) {
                    const auto v = ui.shown.state[i].value;
                    if (v)
                        start(i, 1 - *v);
                } else if (!is_switch(i)) {
                    if (code == CBN_SELENDOK ||
                        (code == CBN_SELCHANGE && !SendMessageW(source, CB_GETDROPPEDSTATE, 0, 0)))
                        start(i, selected(i));
                    else if (code == CBN_SELENDCANCEL)
                        populate(i);
                }
                return 0;
            }
            break;
        }
        case WM_DRAWITEM: {
            auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
            if (d.CtlID == HARDWARE_INFO) {
                draw_hardware(d);
                return TRUE;
            }
            if (d.CtlID == timer_switch_id)
                return SendMessageW(GetParent(h), msg, w, l);
            if (d.CtlID >= SELECT && d.CtlID < SELECT + settings::count && is_switch(d.CtlID - SELECT)) {
                draw_switch(d);
                return TRUE;
            }
            break;
        }
        case WM_DESTROY:
            ui.ready = false;
            ui.closing = true;
            return 0;
        }
    } catch (const std::exception &e) {
        if (msg == WM_CREATE) {
            OutputDebugStringA("PredatorNative System creation: ");
            OutputDebugStringA(e.what());
            OutputDebugStringA("\n");
            return -1;
        }
        populate(-1);
        enable_controls();
        return 0;
    } catch (...) {
        if (msg == WM_CREATE)
            return -1;
        populate(-1);
        enable_controls();
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

void maybe_read() {
    if (ui.active && ui.available && !ui.closing && !ui.initial_started && !ui.busy()) {
        try {
            start(INITIAL_READ);
            ui.initial_started = true;
        } catch (...) {
            enable_controls();
        }
        return;
    }
    if (ui.display_pending && ui.active && ui.available && !ui.busy() && !ui.closing) {
        ui.display_pending = false;
        try {
            start(DISPLAY_READ);
        } catch (...) {
            enable_controls();
        }
        return;
    }
    if (ui.refresh.take(ui.active && ui.expanded, ui.available, ui.busy(), ui.closing)) {
        try {
            start(BATTERY_READ);
        } catch (...) {
            enable_controls();
        }
    }
}
}
}
