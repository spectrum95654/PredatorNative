#include "host_internal.hpp"

namespace hotkeys_host {
namespace detail {
void gui_notify(UINT message, WPARAM w, LPARAM l) noexcept {
    if (auto h = FindWindowW(predator_ipc::gui_window, nullptr))
        PostMessageW(h, message, w, l);
}

HICON tray_icon() {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON,
                                         GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem()),
                                         GetSystemMetricsForDpi(SM_CYSMICON, GetDpiForSystem()), 0));
}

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

void register_class(HINSTANCE instance, const wchar_t *name, WNDPROC proc) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = name;
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Hotkeys window class");
}
}
using namespace detail;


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
        // El fallo se muestra solo en el encabezado de la ventana, si está abierta.
        host.overclock.start([](turbo_oc::Result r) {
            gui_notify(predator_ipc::overclock_error_message, static_cast<WPARAM>(r));
        });
        host.reload();
        host.schedule_auto(3000);
        if (thermal_runtime::remembered()) // Tras el mismo margen de 10 s para el hardware.
            SetTimer(h, thermal_boot_timer, resume_rgb_delay_ms, nullptr);
        gui_notify(state_message);
        auto stop_host = [&] {
            if (host.closing)
                return;
            host.release_thermal();
            host.closing = true;
            host.overclock.stop();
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
