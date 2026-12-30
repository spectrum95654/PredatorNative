#include "thermal_panel.hpp"

namespace thermal_panel {

LRESULT CALLBACK Panel::rename_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    auto self = reinterpret_cast<Panel *>(data);
    if (m == WM_NCDESTROY) {
        RemoveWindowSubclass(h, rename_proc, id);
    } else if (m == WM_KEYDOWN && (w == VK_RETURN || w == VK_ESCAPE)) {
        self->finish_name(w == VK_RETURN);
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}

LRESULT CALLBACK Panel::slot_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    auto self = reinterpret_cast<Panel *>(data);
    if (m == WM_NCDESTROY)
        RemoveWindowSubclass(h, slot_proc, id);
    else if ((m == WM_CONTEXTMENU || m == WM_RBUTTONUP) && !self->starting) {
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (m == WM_RBUTTONUP)
            ClientToScreen(h, &pt);
        if (pt.x == -1 && pt.y == -1) {
            RECT r{};
            GetWindowRect(h, &r);
            pt = {r.left, r.bottom};
        }
        const gdi_engine::PopupItem menu[] = {{1, L"Renombrar perfil"}};
        {
            auto cmd = gdi_engine::popup_context_menu(h, pt, menu, 1);
            if (cmd == 1) {
                try {
                    self->collect();
                    SetWindowTextW(self->name, wide(self->profile().name).c_str());
                    ShowWindow(self->slot, SW_HIDE);
                    ShowWindow(self->name, SW_SHOW);
                    SetFocus(self->name);
                    SendMessageW(self->name, EM_SETSEL, 0, -1);
                } catch (...) {
                    self->status_text(L"No se pudo renombrar.");
                }
            }
        }
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}

bool Panel::auto_start() noexcept {
    DWORD value = 1, size = sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\PredatorNative", L"ThermalAutoStart", RRF_RT_REG_DWORD, nullptr,
                 &value, &size);
    return value != 0;
}

void Panel::set_auto_start(bool on) noexcept {
    const DWORD value = on;
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\PredatorNative", L"ThermalAutoStart", REG_DWORD, &value,
                    sizeof(value));
}

void Panel::start() {
    if (starting || active())
        return;
    try {
        collect();
        if (IsWindowVisible(name))
            finish_name(true);
        preferences_store::save_thermal(draft);
        starting = thermal_runtime::launch();
        refresh_state();
        status_text(starting ? L"Iniciando control térmico…" : L"No se pudo iniciar el controlador.");
    } catch (...) {
        starting = false;
        refresh_state();
        status_text(L"No se pudo iniciar.");
    }
}

void Panel::command(int id, int code) {
    if (updating)
        return;
    if (id == graph_id && code == gdi_engine::GDI_ENGINE_CURVE_CHANGED) {
        if (active() || starting) {
            sync_graph();
            return;
        }
        try {
            gdi_engine::ThermalCurve a, b;
            if (!gdi_engine::get_curve_editor(graph, a, b))
                return;
            auto cpu = model_curve(a), gpu = model_curve(b);
            if (!thermal_model::valid_curve(cpu) || !thermal_model::valid_curve(gpu))
                throw std::runtime_error("Curve");
            profile().cpu = std::move(cpu);
            profile().gpu = std::move(gpu);
            update_markers();
        } catch (...) {
            sync_graph();
            status_text(L"No se pudo editar la curva.");
        }
        return;
    }
    if ((id == view_curve_id || id == view_history_id) && code == BN_CLICKED) {
        history_view = id == view_history_id;
        update_view();
        return;
    }
    if (id == gear_id && code == BN_CLICKED) {
        if (IsWindowVisible(name))
            finish_name(true);
        open_settings();
        return;
    }
    if ((id == channel_id || id == gpu_channel_id) && code == BN_CLICKED) {
        gpu_selected = id == gpu_channel_id;
        InvalidateRect(channel_cpu, nullptr, FALSE);
        InvalidateRect(channel_gpu, nullptr, FALSE);
        sync_graph();
        return;
    }
    if (id == toggle_id && code == BN_CLICKED) {
        if (starting)
            return;
        const bool on = !auto_start();
        set_auto_start(on);
        InvalidateRect(toggle, nullptr, FALSE);
        if (on)
            start();
        else if (active() && !thermal_runtime::stop())
            status_text(L"No se pudo solicitar AUTO.");
        return;
    }
    if ((id == cpu_auto_id || id == gpu_auto_id) && code == BN_CLICKED && !starting) {
        auto before = profile().channels;
        auto bit = id == cpu_auto_id ? 1u : 2u;
        profile().channels ^= bit;
        try {
            if (active()) {
                preferences_store::save_thermal(draft);
                if (!thermal_runtime::set_channels(profile().channels)) {
                    profile().channels = before;
                    preferences_store::save_thermal(draft);
                    throw std::runtime_error("Thermal IPC");
                }
            }
        } catch (...) {
            profile().channels = before;
            status_text(L"No se pudo cambiar AUTO.");
        }
        InvalidateRect(cpu_auto, nullptr, FALSE);
        InvalidateRect(gpu_auto, nullptr, FALSE);
        sync_graph();
        return;
    }
    if (starting)
        return;
    const bool option = (id == interval_id || id == quant_id || id == hyst_id || id == rise_id);
    if (option && code == CBN_SELCHANGE && active()) {
        try {
            collect();
            preferences_store::save_thermal(draft);
            if (!thermal_runtime::reload_settings())
                throw std::runtime_error("Thermal IPC");
            status_text(L"Ajuste aplicado.");
        } catch (...) {
            status_text(L"No se pudo aplicar el ajuste.");
        }
        return;
    }
    if (id == slot_id && code == CBN_SELCHANGE) {
        auto next = SendMessageW(slot, CB_GETCURSEL, 0, 0);
        try {
            collect();
            if (next >= 0 && next < 4) {
                draft.selected = static_cast<unsigned>(next);
                sync();
                if (active()) {
                    preferences_store::save_thermal(draft);
                    thermal_runtime::reload_settings();
                }
            }
        } catch (...) {
            SendMessageW(slot, CB_SETCURSEL, draft.selected, 0);
        }
    } else if (id == save_id && code == BN_CLICKED) {
        try {
            collect();
            if (IsWindowVisible(name))
                finish_name(true);
            preferences_store::save_thermal(draft);
            sync();
            if (active())
                thermal_runtime::reload_settings();
            status_text(L"Perfil guardado.");
        } catch (...) {
            status_text(L"No se pudo guardar.");
        }
    }
}
}
