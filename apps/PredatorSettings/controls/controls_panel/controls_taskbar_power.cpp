#include "controls/controls_panel.hpp"

namespace controls_panel {

// Use Explorer's native auto-hide setting, not window hiding or registry edits.
APPBARDATA Panel::taskbar_data() noexcept {
    APPBARDATA data{};
    data.cbSize = static_cast<DWORD>(sizeof(data));
    data.hWnd = FindWindowW(L"Shell_TrayWnd", nullptr);
    return data;
}

void Panel::present_taskbar(int state) {
    const wchar_t *text = state < 0    ? L"Barra de tareas no disponible"
                          : state == 1 ? L"Mostrar siempre la barra de tareas"
                                       : L"Ocultar automáticamente la barra de tareas";
    set(taskbar, text);
    gdi_engine::set_gdi_engine_tooltip(taskbar, text);
    state_button(taskbar, state == 1 ? gdi_engine::Glyph::TaskbarHide : gdi_engine::Glyph::Taskbar,
                 state);
}

void Panel::toggle_taskbar() {
    auto data = taskbar_data();
    const int state = taskbar_state(data);
    if (state < 0) {
        present_taskbar(state);
        return;
    }
    // Windows 7+ always keeps the taskbar on top. ABM_SETSTATE returns TRUE
    // even on failure, so verify actual state once after this explicit click.
    data.lParam = ABS_ALWAYSONTOP | (state == 0 ? ABS_AUTOHIDE : 0);
    SHAppBarMessage(ABM_SETSTATE, &data);
    data = taskbar_data();
    const int observed = taskbar_state(data);
    present_taskbar(observed);
    if (observed != 1 - state)
        OutputDebugStringW(L"Taskbar auto-hide change not confirmed\n");
}

void Panel::power_menu() {
    const gdi_engine::PopupItem items[] = {
        {1, L"Suspender", true, false,
         [](HDC dc, RECT r, COLORREF ink, COLORREF paper) {
             gdi_engine::draw_list_glyph(dc, gdi_engine::ListGlyph::Moon, r, ink, paper);
         }},
        {2, L"Apagar", true, false, power_icon},
        {3, L"Reiniciar", true, false, [](HDC dc, RECT r, COLORREF ink, COLORREF paper) {
             gdi_engine::draw_list_glyph(dc, gdi_engine::ListGlyph::Refresh, r, ink, paper);
         }}};
    auto n = gdi_engine::popup_menu(power, items, 3, true);
    if (!n)
        return;
    // S0 low-power idle is not S3: SetSuspendState may reject it with Win32 50.
    // Request screen-off through the native window path; Windows manages S0 entry.
    // A successful post is not proof that the system reached low-power idle.
    if (n == 1) {
        SYSTEM_POWER_CAPABILITIES caps{};
        if (GetPwrCapabilities(&caps) && caps.AoAc) {
            HWND root = GetAncestor(parent, GA_ROOT);
            if (!root || !PostMessageW(root, WM_SYSCOMMAND, SC_MONITORPOWER, 2))
                ui_status::show(parent, L"No se pudo solicitar espera moderna (S0).");
            else
                OutputDebugStringW(
                    L"PredatorNative: requested S0 screen-off; entry managed by Windows\n");
            return;
        }
    }
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        ui_status::show(parent, L"No se pudo obtener permiso de apagado.");
        return;
    }
    TOKEN_PRIVILEGES tp{}, previous{};
    DWORD size = sizeof(previous);
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    bool allowed = LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid) != FALSE;
    if (allowed) {
        SetLastError(ERROR_SUCCESS);
        allowed = AdjustTokenPrivileges(token, FALSE, &tp, sizeof(previous), &previous, &size) &&
                  GetLastError() == ERROR_SUCCESS;
    }
    BOOL ok = FALSE;
    DWORD error = allowed ? ERROR_SUCCESS : GetLastError();
    if (allowed) {
        SetLastError(ERROR_SUCCESS);
        ok = n == 1 ? SetSuspendState(FALSE, FALSE, FALSE)
                    : ExitWindowsEx(n == 2 ? EWX_POWEROFF : EWX_REBOOT,
                                    SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_FLAG_PLANNED);
        error = ok ? ERROR_SUCCESS : GetLastError();
        if (previous.PrivilegeCount)
            AdjustTokenPrivileges(token, FALSE, &previous, 0, nullptr, nullptr);
    }
    CloseHandle(token);
    if (!ok) {
        auto text = std::wstring(n == 1 ? L"No se pudo suspender"
                                        : L"No se pudo iniciar la operación de energía") +
                    L" (Win32 " + std::to_wstring(error) + L").";
        ui_status::show(parent, text.c_str());
    }
}
}
