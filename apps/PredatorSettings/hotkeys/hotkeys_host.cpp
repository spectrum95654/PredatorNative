#include "../../common/ipc_names.hpp"
#include "preferences/preferences_store.hpp"
#include "cooling/thermal_runtime.hpp"
#include "predator_version.hpp"
#include "hotkeys_host.hpp"
#include "predator/core/runtime.hpp"
#include "predator/input/touchpad.hpp"
#include "predator/wmi/wmi.hpp"
#include "predator/core/activation.hpp"
#include "predator/protocol/osd_protocol.hpp"
#include "predator/power/profiles.hpp"
#include "predator/core/platform.hpp"
#include "ui/dark_ui.hpp"
#include "battery_osd.hpp"
#include <GDIToast.hpp>
#include <GDIPopup.hpp>
#include <shellapi.h>
#include <thread>
#include <array>
#include <sstream>
#include <filesystem>
#include <memory>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>

namespace hotkeys_host {
namespace {
constexpr auto &gate_name = predator_ipc::hotkeys_gate;
constexpr auto &stop_name = predator_ipc::hotkeys_stop;
constexpr auto &receiver_class = predator_ipc::hotkeys_window;

constexpr UINT tray_message = WM_APP + 205, reload_message = WM_APP + 206,
               show_profile_message = WM_APP + 207;
constexpr UINT tray_id = 1;
constexpr UINT_PTR resume_rgb_timer = 8, auto_profile_timer = 9, battery_osd_timer = 10,
                   deferred_osd_timer = 11, touch_refresh_timer = 12;
// The EC needs a moment to identify the charger after it is plugged in.
constexpr UINT auto_delay_ms = 750, charger_settle_ms = 1200, unplug_osd_ms = 250;
// Match the logon task's 10-second hardware settling time.
constexpr UINT resume_rgb_delay_ms = 10000, unlock_rgb_delay_ms = 3000;
constexpr GUID acdc_source = {0x5d3e9a59, 0xe9D5, 0x4b00, {0xa6, 0xbd, 0xff, 0x34, 0xff, 0x51, 0x65, 0x48}};
constexpr GUID battery_percent = {
    0xa7ad8041, 0xb45a, 0x4cae, {0x87, 0xa3, 0xee, 0xcb, 0xb4, 0x68, 0xa9, 0xe1}};

void gui_notify(UINT message, WPARAM w = 0, LPARAM l = 0) noexcept {
    if (auto h = FindWindowW(predator_ipc::gui_window, nullptr))
        PostMessageW(h, message, w, l);
}

HICON tray_icon() {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON,
                                         GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem()),
                                         GetSystemMetricsForDpi(SM_CYSMICON, GetDpiForSystem()), 0));
}

struct Handle {
    HANDLE h = nullptr;

    ~Handle() {
        if (h)
            CloseHandle(h);
    }
};

std::filesystem::path executable() {
    std::wstring p(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, p.data(), static_cast<DWORD>(p.size()));
    if (!n || n >= p.size())
        throw std::runtime_error("Executable path");
    p.resize(n);
    return p;
}

bool launch(const wchar_t *args) {
    auto exe = executable();
    std::wstring cmd = L"\"" + exe.wstring() + L"\"";
    if (*args) {
        cmd += L" ";
        cmd += args;
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, *args ? 0 : CREATE_SUSPENDED,
                        nullptr, nullptr, &si, &pi))
        return false;
    if (!*args) {
        AllowSetForegroundWindow(pi.dwProcessId);
        if (ResumeThread(pi.hThread) == static_cast<DWORD>(-1)) {
            TerminateProcess(pi.hProcess, 2);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return false;
        }
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

struct Host {
    std::unique_ptr<predator::Runtime> runtime;
    gdi_engine::TextToast indicator;
    hotkeys_model::Preferences prefs{};
    HWND window{};
    HICON icon{};
    bool icon_added = false, version4 = false;
    UINT taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    std::thread direct;
    bool closing = false, menu_query = false, auto_query = false, auto_pending = false, suspended = false,
         resume_rgb_pending = false, resume_rgb_armed = false, resume_seen = false, session_locked = false;
    ULONGLONG resume_rgb_due = 0;
    HPOWERNOTIFY source_notify{}, percent_notify{};
    unsigned direct_result = 255;
    std::optional<predator::ProfileStatus> menu_status;
    POINT menu_point{};
    std::optional<DWORD> power_condition; // GUID_ACDC_POWER_SOURCE: 0 mains, 1 battery
    std::optional<predator::PowerSource> auto_source; // written by `direct`, read after join
    bool battery_pending = false;
    ULONGLONG auto_due = 0, battery_osd_until = 0, touch_recover_until = 0;
    std::optional<predator::OsdState> deferred_osd;
    thermal_runtime::Handle thermal_process, thermal_gate, thermal_clean, thermal_stop_event;
    bool thermal_warned = false;

    std::optional<bool> physical_touch() const noexcept {
        return runtime ? runtime->touchpad_state() : std::nullopt;
    }

    std::optional<bool> effective_touch() const noexcept {
        return predator::effective_touchpad(predator::windows_touchpad_enabled(), physical_touch());
    }

    static unsigned touch_code(std::optional<bool> state) noexcept {
        return state ? (*state ? 2 : 1) : 0;
    }

    bool watch_thermal(DWORD pid, HWND worker) {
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

    void thermal_alert(WPARAM status) {
        if (status != 3) {
            thermal_warned = false;
            return;
        }
        if (thermal_warned || !icon_added)
            return;
        thermal_warned = true;
        auto n = tray_data();
        n.uFlags = NIF_INFO;
        n.dwInfoFlags = NIIF_ERROR;
        lstrcpynW(n.szInfoTitle, L"PredatorNative", 64);
        lstrcpynW(n.szInfo, L"AUTO no confirmado. Restablece Automático.", 256);
        Shell_NotifyIconW(NIM_MODIFY, &n);
    }

    void release_thermal() {
        thermal_process.reset();
        thermal_clean.reset();
        thermal_stop_event.reset();
        thermal_gate.reset();
    }

    void thermal_finished() {
        DWORD exit_code = 2;
        GetExitCodeProcess(thermal_process.h, &exit_code);
        const bool clean = WaitForSingleObject(thermal_clean.h, 0) == WAIT_OBJECT_0;
        if (clean) {
            release_thermal();
            thermal_runtime::notify(exit_code == 0 ? 0 : exit_code == 3 ? 3 : 2);
            return;
        }
        const bool ok = thermal_runtime::emergency_auto();
        release_thermal();
        thermal_runtime::notify(ok ? 2 : 3);
    }

    ~Host() {
        if (direct.joinable())
            direct.join();
        remove_icon();
        if (icon)
            DestroyIcon(icon);
        hide();
    }

    NOTIFYICONDATAW tray_data() {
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

    void remove_icon() {
        if (icon_added) {
            auto n = tray_data();
            Shell_NotifyIconW(NIM_DELETE, &n);
            icon_added = false;
        }
    }

    void sync_icon() {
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

    // Later events coalesce and never shorten a pending settling wait.
    void schedule_auto(UINT delay = auto_delay_ms) {
        if (!closing && !suspended) {
            const auto now = GetTickCount64();
            const auto due = now + delay;
            if (!auto_pending || due > auto_due)
                auto_due = due;
            auto_pending = true;
            SetTimer(window, auto_profile_timer,
                     auto_due > now ? static_cast<UINT>(auto_due - now) : 1, nullptr);
        }
    }

    void automatic() {
        KillTimer(window, auto_profile_timer);
        if (closing || suspended || !auto_pending || direct.joinable())
            return;
        auto_pending = false;
        auto_query = true;
        menu_query = false;
        direct_result = 254;
        auto_source.reset();
        const auto threshold = prefs.eco_threshold;
        try {
            direct = std::thread([this, threshold] {
                try {
                    auto change = predator::apply_automatic_profile(threshold, &auto_source);
                    if (change)
                        direct_result = static_cast<unsigned>(change->after);
                } catch (...) {
                    direct_result = 255;
                }
            });
        } catch (...) {
            auto_query = false;
            charger_known();
        }
    }

    void reload() {
        const auto old = prefs.eco_threshold;
        prefs = load();
        if (runtime)
            runtime->profile_mask(prefs.profiles);
        sync_icon();
        if (old != prefs.eco_threshold)
            schedule_auto();
    }

    void activate() {
        open_settings();
    }

    void cancel_resume_rgb() noexcept {
        KillTimer(window, resume_rgb_timer);
        resume_rgb_pending = false;
        resume_rgb_armed = false;
        resume_rgb_due = 0;
    }

    void arm_resume_rgb(UINT delay = resume_rgb_delay_ms) noexcept {
        if (!closing && !session_locked && resume_rgb_pending && !resume_rgb_armed) {
            resume_rgb_armed = SetTimer(window, resume_rgb_timer, delay, nullptr) != 0;
            resume_rgb_due = resume_rgb_armed ? GetTickCount64() + delay : 0;
        }
    }

    // Resume without a locked session uses the existing settling delay. When locked,
    // the unlock event is authoritative; cancel stale timers and coalesce events.
    // Windows reports the current value on registration: only real changes show the OSD.
    // Unplug needs no EC; on plug the automatic profile's single query also feeds the OSD.
    void power_condition_changed(DWORD value) {
        const bool changed = power_condition && *power_condition != value;
        power_condition = value;
        if (!changed || closing || suspended)
            return;
        KillTimer(window, battery_osd_timer);
        battery_pending = true;
        if (value != 0)
            SetTimer(window, battery_osd_timer, unplug_osd_ms, nullptr);
        schedule_auto(value == 0 ? charger_settle_ms : auto_delay_ms);
    }

    void show_unplugged() {
        KillTimer(window, battery_osd_timer);
        if (battery_pending && power_condition && *power_condition != 0)
            show_battery(battery_osd::Source::Battery);
    }

    void charger_known() {
        if (!battery_pending || !power_condition || *power_condition != 0)
            return;
        auto source = battery_osd::Source::Plugged;
        if (auto_source == predator::PowerSource::AC)
            source = battery_osd::Source::Charger;
        else if (auto_source == predator::PowerSource::UsbPd)
            source = battery_osd::Source::UsbPd;
        show_battery(source);
    }

    // Fn+F10 reports "enabled" but Windows still has the touchpad off (turned off from
    // the app, mouse removed): turn Windows back on. Event driven, no polling.
    void recover_touchpad() {
        const auto now = GetTickCount64();
        if (now < touch_recover_until)
            return;
        if (predator::windows_touchpad_enabled() == std::optional<bool>(false) &&
            predator::send_windows_touchpad_toggle()) {
            touch_recover_until = now + 1000;
            SetTimer(window, touch_refresh_timer, 400, nullptr);
        }
    }

    void show_battery(battery_osd::Source source) {
        battery_pending = false;
        SYSTEM_POWER_STATUS status{};
        if (!closing && !suspended && !session_locked && GetSystemPowerStatus(&status) &&
            status.BatteryLifePercent <= 100) {
            const bool dark = apply_system_theme();
            if (indicator.show_icon(window, battery_osd::name(source), battery_osd::paint,
                                    battery_osd::pack(status.BatteryLifePercent, source, dark),
                                    battery_osd::duration_ms))
                battery_osd_until = GetTickCount64() + battery_osd::duration_ms;
        }
        if (deferred_osd) {
            const auto now = GetTickCount64();
            const UINT delay = battery_osd_until > now ? static_cast<UINT>(battery_osd_until - now) : 1;
            SetTimer(window, deferred_osd_timer, delay, nullptr);
        }
    }

    // The automatic profile change follows the charger: queue it behind the battery OSD.
    void show_after_battery(predator::OsdState state) {
        const auto now = GetTickCount64();
        if (!battery_pending && now >= battery_osd_until) {
            show(state);
            return;
        }
        deferred_osd = state;
        if (!battery_pending)
            SetTimer(window, deferred_osd_timer, static_cast<UINT>(battery_osd_until - now), nullptr);
    }

    void show_deferred() {
        KillTimer(window, deferred_osd_timer);
        if (deferred_osd && !closing && !session_locked)
            show(*deferred_osd);
        deferred_osd.reset();
    }

    void cancel_battery_osd() noexcept {
        KillTimer(window, battery_osd_timer);
        KillTimer(window, deferred_osd_timer);
        battery_pending = false;
        deferred_osd.reset();
    }

    void power_event(WPARAM w, LPARAM l) {
        if (w == PBT_APMSUSPEND) {
            suspended = true;
            auto_pending = false;
            KillTimer(window, auto_profile_timer);
            cancel_battery_osd();
            cancel_resume_rgb();
            resume_seen = false;
            return;
        }
        if ((w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND) && !resume_seen) {
            suspended = false;
            resume_seen = true;
            resume_rgb_pending = true;
            arm_resume_rgb();
            schedule_auto(3000);
            return;
        }
        bool changed = w == PBT_APMPOWERSTATUSCHANGE;
        if (w == PBT_POWERSETTINGCHANGE && l) {
            const auto *data = reinterpret_cast<const POWERBROADCAST_SETTING *>(l);
            changed = IsEqualGUID(data->PowerSetting, acdc_source) ||
                      IsEqualGUID(data->PowerSetting, battery_percent);
            if (IsEqualGUID(data->PowerSetting, acdc_source) && data->DataLength >= sizeof(DWORD)) {
                DWORD value = 0;
                std::memcpy(&value, data->Data, sizeof(value));
                power_condition_changed(value);
            }
        }
        if (changed) {
            if (resume_rgb_pending)
                arm_resume_rgb();
            schedule_auto();
        }
    }

    void session_changed(predator::SessionChange s) {
        if (s == predator::SessionChange::Suspend || s == predator::SessionChange::Lock)
            hide();
        if (s == predator::SessionChange::Lock) {
            session_locked = true;
            KillTimer(window, resume_rgb_timer);
            resume_rgb_armed = false;
        }
        if (s == predator::SessionChange::Unlock) {
            session_locked = false;
            KillTimer(window, resume_rgb_timer);
            resume_rgb_armed = false;
            resume_rgb_pending = true;
            arm_resume_rgb(unlock_rgb_delay_ms);
        }
        if (s == predator::SessionChange::Logoff) {
            cancel_resume_rgb();
        }
    }

    void restore_after_resume() {
        if (!resume_rgb_armed || GetTickCount64() < resume_rgb_due)
            return;
        KillTimer(window, resume_rgb_timer);
        resume_rgb_armed = false;
        if (closing || session_locked || !resume_rgb_pending)
            return;
        try {
            if (launch(L"--restore-unlock"))
                resume_rgb_pending = false;
        } catch (...) {}
    }

    void change_profile(predator::Profile p) {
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

    void request_menu() {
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

    void finish_direct() {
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
    POINT tray_anchor(POINT cursor) const {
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

    void menu(const std::optional<predator::ProfileStatus> &status, POINT pt) {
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

    void hide() noexcept {
        indicator.close();
    }

    bool apply_system_theme() noexcept {
        DWORD light = 1, size = sizeof(light);
        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
        gdi_engine::set_window_theme(window, light == 0);
        return light == 0;
    }

    void show(predator::OsdState state) {
        apply_system_theme();
        indicator.show_osd(window, static_cast<gdi_engine::OsdState>(state), 0,
                           predator::osd_reference_duration_ms);
    }
};

LRESULT CALLBACK receiver(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto cs = reinterpret_cast<CREATESTRUCTW *>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto host = reinterpret_cast<Host *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_QUERYENDSESSION)
        return TRUE;
    if (m == WM_CLOSE) {
        PostQuitMessage(0);
        return 0;
    }
    if (m == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    if (host) {
        try {
            if (m == predator_ipc::thermal_alert_message) {
                host->thermal_alert(w);
                return 0;
            }
            if (m == predator_ipc::thermal_watch_message)
                return host->watch_thermal(static_cast<DWORD>(w), reinterpret_cast<HWND>(l)) ? 1 : 0;
            if (host->closing)
                return DefWindowProcW(h, m, w, l);
            static unsigned last_page = 5; // host process lifetime, never persisted
            if (m == predator_ipc::touchpad_get_message)
                return Host::touch_code(host->effective_touch());
            if (m == predator_ipc::touchpad_set_message)
                return 0; // Legacy write IPC deliberately rejected.
            if (m == predator_ipc::touchpad_osd_message && w <= 1) {
                host->show(predator::touchpad_osd(w == 1));
                return 0;
            }
            if (m == WM_TIMER && w == battery_osd_timer) {
                host->show_unplugged();
                return 0;
            }
            if (m == WM_TIMER && w == touch_refresh_timer) {
                KillTimer(h, touch_refresh_timer);
                gui_notify(predator_ipc::touchpad_state_message, Host::touch_code(host->effective_touch()));
                return 0;
            }
            if (m == WM_APP + 102 && w == 1)
                host->recover_touchpad(); // the runtime still processes the event below
            if (m == WM_TIMER && w == deferred_osd_timer) {
                host->show_deferred();
                return 0;
            }
            if (m == predator_ipc::page_get_message)
                return last_page + 1;
            if (m == predator_ipc::page_set_message) {
                if (w < 6)
                    last_page = static_cast<unsigned>(w);
                return 1;
            }
            if (m == host->taskbar_created && m != 0) {
                host->icon_added = false;
                host->sync_icon();
                return 0;
            }
            if (m == tray_message) {
                auto event = LOWORD(l);
                if (event == WM_CONTEXTMENU || (!host->version4 && event == WM_RBUTTONUP))
                    host->request_menu();
                else if (event == NIN_SELECT || event == NIN_KEYSELECT ||
                         (!host->version4 && event == WM_LBUTTONUP))
                    open_settings();
                return 0;
            }
            if (m == WM_TIMER && w == auto_profile_timer) {
                host->automatic();
                return 0;
            }
            if (m == WM_TIMER && w == resume_rgb_timer) {
                host->restore_after_resume();
                return 0;
            }

            if (m == reload_message) {
                host->reload();
                return 0;
            }
            if (m == show_profile_message && w <= 4) {
                host->show(predator::profile_osd(static_cast<predator::Profile>(w)));
                return 0;
            }
            if (m == WM_POWERBROADCAST)
                host->power_event(w, l);
            if (m == WM_APP + 103 && w <= 4)
                gui_notify(profile_message);
            if (host->runtime && host->runtime->process(m, w, l)) {
                if (m == WM_APP + 100 || m == WM_APP + 101)
                    gui_notify(predator_ipc::mic_state_message);
                if (m == WM_APP + 102 || m == WM_POWERBROADCAST) {
                    gui_notify(predator_ipc::touchpad_state_message,
                               Host::touch_code(host->effective_touch()));
                }
                return m == WM_POWERBROADCAST ? TRUE : 0;
            }
        } catch (...) {}
    }
    return DefWindowProcW(h, m, w, l);
}

void register_class(HINSTANCE instance, const wchar_t *name, WNDPROC proc) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = name;
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Hotkeys window class");
}
}

hotkeys_model::Preferences load() {
    auto p = preferences_store::load().hotkeys;
    return p;
}

void reload_preferences() noexcept {
    if (auto h = FindWindowW(receiver_class, nullptr))
        PostMessageW(h, reload_message, 0, 0);
}

void save(hotkeys_model::Preferences p) {
    preferences_store::save_hotkeys(p);
    reload_preferences();
}

bool running() noexcept {
    return FindWindowW(receiver_class, nullptr) != nullptr;
}

void notify_profile(predator::Profile p) noexcept {
    if (auto h = FindWindowW(receiver_class, nullptr))
        PostMessageW(h, show_profile_message, static_cast<WPARAM>(p), 0);
}

void open_settings() noexcept {
    try {
        if (auto h = FindWindowW(predator_ipc::gui_window, nullptr)) {
            PostMessageW(h, WM_CLOSE, 0, 0);
            return;
        }
        launch(L"");
    } catch (...) {}
}

int run(HINSTANCE instance) {
    Handle stop_event{CreateEventW(nullptr, TRUE, FALSE, stop_name)};
    if (!stop_event.h)
        return 2;
    Handle gate{CreateMutexW(nullptr, FALSE, gate_name)};
    auto last = GetLastError();
    if (!gate.h)
        return 2;
    if (last == ERROR_ALREADY_EXISTS)
        return 0;
    ResetEvent(stop_event.h);
    predator::wmi::ComApartment com; // Core Audio and Task Scheduler
    Host host;
    host.prefs = load();
    // One-time startup registration/repair. Installer registers this task unconditionally.
    try {
        if (!startup_enabled())
            startup_enabled(true);
    } catch (...) {}
    register_class(instance, receiver_class, receiver);
    HWND h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, receiver_class, L"", WS_POPUP, 0, 0, 0, 0,
                             nullptr, nullptr, instance, &host);
    if (!h)
        return 2;
    host.window = h;
    host.source_notify = RegisterPowerSettingNotification(h, &acdc_source, DEVICE_NOTIFY_WINDOW_HANDLE);
    host.percent_notify = RegisterPowerSettingNotification(h, &battery_percent, DEVICE_NOTIFY_WINDOW_HANDLE);
    int result = 0;
    try {
        predator::RuntimeOptions options{};
        options.profile_button = true;
        options.profile_mask = host.prefs.profiles;
        predator::ControllerCallbacks cb;
        cb.activate = [&]() { host.activate(); };
        cb.show_osd = [&](predator::OsdState s) { host.show(s); };
        cb.session = [&](predator::SessionChange s) { host.session_changed(s); };
        host.runtime = std::make_unique<predator::Runtime>(h, WM_APP + 100, std::move(cb),
                                                           predator::Preferences{}, options);
        host.reload();
        host.schedule_auto(3000);
        gui_notify(state_message);
        auto stop_host = [&] {
            if (host.closing)
                return;
            host.release_thermal();
            host.closing = true;
            KillTimer(h, auto_profile_timer);
            host.cancel_battery_osd();
            host.cancel_resume_rgb();
            host.hide();
            host.remove_icon();
            host.runtime->begin_stop();
        };
        for (;;) {
            HANDLE handles[4]{};
            int kinds[4]{};
            DWORD count = 0;
            if (!host.closing) {
                handles[count] = stop_event.h;
                kinds[count++] = 0;
            }
            if (auto worker = host.runtime->worker_handle()) {
                handles[count] = worker;
                kinds[count++] = 1;
            }
            if (host.direct.joinable()) {
                handles[count] = host.direct.native_handle();
                kinds[count++] = 2;
            }
            if (host.thermal_process.h) {
                handles[count] = host.thermal_process.h;
                kinds[count++] = 3;
            }
            if (host.closing && !count)
                break;
            auto r = MsgWaitForMultipleObjectsEx(count, handles, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            if (r < WAIT_OBJECT_0 + count) {
                switch (kinds[r - WAIT_OBJECT_0]) {
                case 0:
                    stop_host();
                    break;
                case 1:
                    host.runtime->worker_finished();
                    break;
                case 2:
                    host.finish_direct();
                    break;
                case 3:
                    host.thermal_finished();
                    break;
                }
                continue;
            }
            if (r != WAIT_OBJECT_0 + count) {
                result = 2;
                break;
            }
            MSG m{};
            if (!PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
                continue;
            if (m.message == WM_QUIT) {
                stop_host();
                continue;
            }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }

    } catch (...) {
        result = 2;
    }
    if (host.direct.joinable())
        host.direct.join();
    host.runtime.reset();
    host.hide();
    host.remove_icon();
    if (host.source_notify)
        UnregisterPowerSettingNotification(host.source_notify);
    if (host.percent_notify)
        UnregisterPowerSettingNotification(host.percent_notify);
    if (IsWindow(h))
        DestroyWindow(h);
    CloseHandle(gate.h);
    gate.h = nullptr;
    gui_notify(state_message);
    return result;
}
}
