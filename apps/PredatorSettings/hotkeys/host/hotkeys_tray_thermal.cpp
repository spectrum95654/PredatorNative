#include "host_internal.hpp"

namespace hotkeys_host {
namespace detail {

bool Host::watch_thermal(DWORD pid, HWND worker) {
    if (closing || thermal_process.h || thermal_gate.h || !pid || !worker)
        return false;
    DWORD actual = 0;
    GetWindowThreadProcessId(worker, &actual);
    wchar_t cls[64]{};
    if (actual != pid || !GetClassNameW(worker, cls, 64) ||
        lstrcmpW(cls, thermal_runtime::window_name) != 0)
        return false;
    thermal_process.h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    thermal_gate.h = OpenMutexW(SYNCHRONIZE, FALSE, predator_ipc::thermal_gate);
    thermal_clean.h = OpenEventW(SYNCHRONIZE, FALSE, predator_ipc::thermal_clean);
    thermal_stop_event.h = OpenEventW(EVENT_MODIFY_STATE, FALSE, predator_ipc::thermal_stop);
    if (thermal_process.h && thermal_gate.h && thermal_clean.h && thermal_stop_event.h)
        return true;
    release_thermal();
    return false;
}

void Host::release_thermal() {
    thermal_process.reset();
    thermal_clean.reset();
    thermal_stop_event.reset();
    thermal_gate.reset();
}

void Host::thermal_finished() {
    DWORD exit_code = 2;
    GetExitCodeProcess(thermal_process.h, &exit_code);
    const bool clean = WaitForSingleObject(thermal_clean.h, 0) == WAIT_OBJECT_0;
    release_thermal();
    // Si el proceso cae sin cerrar limpio no se envía AUTO: la EC protege los ventiladores.
    thermal_runtime::notify(clean && exit_code == 0 ? 0 : 2);
}

Host::~Host() {
    if (direct.joinable())
        direct.join();
    remove_icon();
    if (icon)
        DestroyIcon(icon);
    hide();
}

NOTIFYICONDATAW Host::tray_data() {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window;
    n.uID = tray_id;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = tray_message;
    n.hIcon = icon;
    lstrcpynW(n.szTip, L"PredatorNative", static_cast<int>(sizeof(n.szTip) / sizeof(wchar_t)));
    return n;
}

void Host::remove_icon() {
    if (icon_added) {
        auto n = tray_data();
        Shell_NotifyIconW(NIM_DELETE, &n);
        icon_added = false;
    }
}

void Host::sync_icon() {
    if (icon_added)
        return;
    if (!icon)
        icon = tray_icon();
    if (!icon)
        return;
    auto n = tray_data();
    icon_added = Shell_NotifyIconW(NIM_ADD, &n) != FALSE;
    if (icon_added) {
        n.uVersion = NOTIFYICON_VERSION_4;
        version4 = Shell_NotifyIconW(NIM_SETVERSION, &n) != FALSE;
    }
}
}
}
