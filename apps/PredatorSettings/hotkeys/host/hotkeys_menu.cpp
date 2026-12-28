#include "host_internal.hpp"

namespace hotkeys_host {
namespace detail {

void Host::change_profile(predator::Profile p) {
    if (closing || direct.joinable())
        return;
    menu_query = false;
    direct_result = 255;
    direct = std::thread([this, p] {
        try {
            const bool changed = predator::set_profile(p);
            direct_result = static_cast<unsigned>(p) + (changed ? 0u : 10u);
        } catch (...) {}
    });
}

void Host::request_menu() {
    if (closing || direct.joinable())
        return;
    GetCursorPos(&menu_point);
    menu_query = true;
    menu_status.reset();
    direct = std::thread([this] {
        try {
            menu_status = predator::profile_status();
        } catch (...) {}
    });
}

void Host::finish_direct() {
    if (!direct.joinable())
        return;
    direct.join();
    if (closing)
        return;
    if (menu_query) {
        menu_query = false;
        menu(menu_status, menu_point);
        if (auto_pending)
            schedule_auto();
        return;
    }
    if (auto_query) {
        auto_query = false;
        if (auto_profile)
            overclock_profile(*auto_profile);
        // A newer power change is still settling: its own run will show the charger.
        if (!auto_pending)
            charger_known();
        if (direct_result <= 4 && !suspended) {
            show_after_battery(predator::profile_osd(static_cast<predator::Profile>(direct_result)));
            gui_notify(profile_message);
        } else if (direct_result == 255 && !suspended)
            gui_notify(profile_error_message);
        if (auto_pending)
            schedule_auto();
        return;
    }
    if (auto_pending)
        schedule_auto();
    if (direct_result <= 14) // cambio desde la bandeja; +10 si ya estaba puesto
        overclock_profile(static_cast<predator::Profile>(direct_result % 10));
    if (direct_result <= 4)
        show(predator::profile_osd(static_cast<predator::Profile>(direct_result)));
    gui_notify(profile_message);
    if (direct_result == 255) {
        if (auto h = FindWindowW(predator_ipc::gui_window, nullptr))
            PostMessageW(h, profile_error_message, 0, 0);
        else if (icon_added) {
            auto n = tray_data();
            n.uFlags = NIF_INFO;
            n.dwInfoFlags = NIIF_WARNING;
            lstrcpynW(n.szInfoTitle, L"PredatorNative", 64);
            lstrcpynW(n.szInfo, L"No se pudo confirmar el perfil solicitado.", 256);
            Shell_NotifyIconW(NIM_MODIFY, &n);
        }
    }
}

// Punto de anclaje: el icono de la bandeja, fuera de la barra de tareas.
POINT Host::tray_anchor(POINT cursor) const {
    POINT pt = cursor;
    NOTIFYICONIDENTIFIER id{};
    id.cbSize = sizeof(id);
    id.hWnd = window;
    id.uID = tray_id;
    RECT icon_rect{};
    if (SUCCEEDED(Shell_NotifyIconGetRect(&id, &icon_rect)))
        pt = {icon_rect.left, (icon_rect.top + icon_rect.bottom) / 2};

    // Sale por el borde interior de la barra (también si se oculta sola).
    APPBARDATA bar{};
    bar.cbSize = sizeof(bar);
    if (SHAppBarMessage(ABM_GETTASKBARPOS, &bar) && PtInRect(&bar.rc, pt)) {
        if (bar.uEdge == ABE_BOTTOM)
            pt.y = bar.rc.top;
        else if (bar.uEdge == ABE_TOP)
            pt.y = bar.rc.bottom;
        else if (bar.uEdge == ABE_LEFT)
            pt.x = bar.rc.right;
        else
            pt.x = bar.rc.left;
    }

    // Nunca fuera del área de trabajo del monitor donde está el icono.
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi)) {
        pt.x = pt.x < mi.rcWork.left ? mi.rcWork.left : pt.x > mi.rcWork.right ? mi.rcWork.right : pt.x;
        pt.y = pt.y < mi.rcWork.top ? mi.rcWork.top : pt.y > mi.rcWork.bottom ? mi.rcWork.bottom : pt.y;
    }
    return pt;
}

void Host::menu(const std::optional<predator::ProfileStatus> &status, POINT pt) {
    const gdi_engine::PopupIconPainter icons[] = {
        gdi_engine::predator_action_icon<gdi_engine::PredatorGlyph::ProfileEco>,
        gdi_engine::predator_action_icon<gdi_engine::PredatorGlyph::ProfileSilent>,
        gdi_engine::predator_action_icon<gdi_engine::PredatorGlyph::ProfileBalanced>,
        gdi_engine::predator_action_icon<gdi_engine::PredatorGlyph::ProfilePerformance>,
        gdi_engine::predator_action_icon<gdi_engine::PredatorGlyph::ProfileTurbo>};
    gdi_engine::PopupItem rows[7]{};
    rows[0] = {1, L"Abrir PredatorNative"};
    for (unsigned i = 0; i < 5; ++i) {
        auto p = hotkeys_model::from_tile(i);
        rows[i + 2] = {10 + i, hotkeys_model::names[i],
                       status && bool(status->available & predator::profile_bit(p)),
                       status && status->current == p, icons[i]};
    }
    const POINT anchor = tray_anchor(pt);
    // La ventana anfitriona se mueve al icono para usar la escala DPI de ese monitor.
    SetWindowPos(window, HWND_TOPMOST, anchor.x, anchor.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    SetForegroundWindow(window);
    auto cmd = gdi_engine::popup_context_menu_compact(window, anchor, rows, 7);
    PostMessageW(window, WM_NULL, 0, 0);
    if (cmd == 1)
        open_settings();
    else if (cmd >= 10 && cmd < 15)
        change_profile(hotkeys_model::from_tile(cmd - 10));
}

bool Host::apply_system_theme() noexcept {
    DWORD light = 1, size = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    gdi_engine::set_window_theme(window, light == 0);
    return light == 0;
}

void Host::show(predator::OsdState state) {
    apply_system_theme();
    indicator.show_osd(window, static_cast<gdi_engine::OsdState>(state), 0,
                       predator::osd_reference_duration_ms);
}
}
}
