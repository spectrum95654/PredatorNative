#pragma once
// Active only on demand. No mandatory Hotkeys dependency or periodic mode reads.
#include <windows.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include "thermal_model.hpp"
#include "preferences_store.hpp"
#include "../common/ipc_names.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include "predator/config_protocol.hpp"

namespace thermal_runtime {
inline constexpr auto &stop_name = predator_ipc::thermal_stop;
inline constexpr wchar_t window_name[] = L"PredatorNative.Thermal.Worker";
inline constexpr wchar_t status_name[] = L"PredatorNative.Thermal.Status";

inline WPARAM current_status() noexcept {
    auto h = FindWindowW(window_name, nullptr);
    auto v = h ? reinterpret_cast<UINT_PTR>(GetPropW(h, status_name)) : 0;
    return v ? v - 1 : 0;
}

struct Handle {
    HANDLE h{};

    ~Handle() {
        reset();
    }

    Handle() = default;
    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;

    void reset(HANDLE next = nullptr) noexcept {
        if (h)
            CloseHandle(h);
        h = next;
    }
};

inline void notify(WPARAM status = 0) noexcept {
    if (auto h = FindWindowW(predator_ipc::gui_window, nullptr))
        PostMessageW(h, predator_ipc::thermal_state_message, status, 0);
    if (auto h = FindWindowW(predator_ipc::hotkeys_window, nullptr))
        PostMessageW(h, predator_ipc::thermal_alert_message, status, 0);
}

inline bool stop() noexcept {
    Handle event;
    event.h = OpenEventW(EVENT_MODIFY_STATE, FALSE, stop_name);
    return event.h && SetEvent(event.h);
}

inline bool launch() {
    std::wstring exe(32768, L'\0');
    auto n = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
    if (!n || n >= exe.size())
        return false;
    exe.resize(n);
    auto cmd = L"\"" + exe + L"\" --thermal";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

inline uint64_t call(predator::Wmi &w, const wchar_t *m, uint64_t v, bool write = false) {
    return w.acer_call(L"AcerGamingFunction", m, v, write);
}

inline bool restore_auto(predator::Wmi &w) {
    call(w, L"SetGamingFanBehavior", 0x410009, true);
    return true;
}

inline bool emergency_auto() noexcept {
    try {
        predator::OperationLock lock;
        predator::Wmi w(L"ROOT\\WMI");
        return restore_auto(w);
    } catch (...) {
        return false;
    }
}

inline constexpr wchar_t telemetry_name[] = L"PredatorNative.Thermal.Telemetry";
inline constexpr wchar_t timestamp_name[] = L"PredatorNative.Thermal.Timestamp";
inline constexpr wchar_t view_name[] = L"PredatorNative.Thermal.View";
inline constexpr unsigned channel_message = WM_APP + 131, view_message = WM_APP + 132;

inline bool set_channels(unsigned mask) noexcept {
    auto h = FindWindowW(window_name, nullptr);
    return h && PostMessageW(h, channel_message, mask, 0);
}

inline void request_view() noexcept {
    if (auto h = FindWindowW(window_name, nullptr))
        PostMessageW(h, view_message, 0, 0);
}

inline bool view_visible() noexcept {
    auto h = FindWindowW(predator_ipc::gui_window, nullptr);
    auto panel = h ? reinterpret_cast<HWND>(GetPropW(h, view_name)) : nullptr;
    return panel && IsWindowVisible(panel) && !IsIconic(h);
}

inline thermal_model::Telemetry current_telemetry(uint64_t *stamp = nullptr) noexcept {
    if (stamp)
        *stamp = 0;
    auto h = FindWindowW(window_name, nullptr);
    if (!h)
        return {};
    auto tick = reinterpret_cast<UINT_PTR>(GetPropW(h, timestamp_name));
    if (!tick || GetTickCount64() - tick > 5000)
        return {};
    auto data = reinterpret_cast<UINT_PTR>(GetPropW(h, telemetry_name));
    if (tick != reinterpret_cast<UINT_PTR>(GetPropW(h, timestamp_name)))
        return {};
    if (stamp)
        *stamp = tick;
    return data ? thermal_model::unpack(data) : thermal_model::Telemetry{};
}

inline unsigned temperature(predator::Wmi &w, unsigned selector) {
    return predator::sensor_value(call(w, L"GetGamingSysInfo", selector), true).value_or(0);
}

inline unsigned optional_temperature(predator::Wmi &w, unsigned selector) noexcept {
    try {
        return temperature(w, selector);
    } catch (...) {
        return 0;
    }
}

class Controller {
    std::unique_ptr<predator::Wmi> w;
    thermal_model::Control cpu, gpu;
    std::optional<unsigned> sent_cpu, sent_gpu;
    uint64_t next_curve = 0, interval;
    unsigned target, mask = 0;
    bool modified = false, waiting = false, auto_attempt_failed = false, mode_known = false;

    static predator::ManualFan fan(unsigned channels) {
        return channels == 1   ? predator::ManualFan::Cpu
               : channels == 2 ? predator::ManualFan::Gpu
                               : predator::ManualFan::Both;
    }

    unsigned behavior() {
        return static_cast<unsigned>(call(*w, L"GetGamingFanBehavior", 9) >> 8);
    }

    void connect() {
        if (!w)
            w = std::make_unique<predator::Wmi>(L"ROOT\\WMI");
    }

    void write(predator::ManualFan channel, unsigned v, std::optional<unsigned> &sent) {
        modified = true;
        call(*w, L"SetGamingFanSpeed", predator::fan_speed_command(channel, v), true);
        sent = v;
    }

    void request_auto() {
        auto_attempt_failed = true;
        restore_auto(*w);
        auto_attempt_failed = false;
    }

    void clear() {
        mask = 0;
        modified = false;
        sent_cpu.reset();
        sent_gpu.reset();
        cpu.initialized = gpu.initialized = false;
        next_curve = 0;
    }

public:
    thermal_model::Telemetry telemetry{};

    explicit Controller(const thermal_model::Profile &p)
        : cpu{thermal_model::compile(p.cpu, p.quant), p.hysteresis},
          gpu{thermal_model::compile(p.gpu, p.quant), p.hysteresis},
          interval(static_cast<uint64_t>(p.seconds) * 1000), target(p.channels) {
        if (!thermal_model::valid(p))
            throw std::invalid_argument("Thermal profile");
    }

    bool idle() const noexcept {
        return target == 0;
    }

    void channels(unsigned value) noexcept {
        if (thermal_model::valid_channels(value))
            target = value;
    }

    // 0 running, 4 no selected sensor, 6 partial, 7 both AUTO.
    WPARAM sample(bool visible) {
        telemetry = {};
        if (!target && mode_known && !mask && !visible)
            return 7;
        predator::OperationLock lock;
        if (!target && mode_known && !mask) {
            try {
                connect();
                if (visible) {
                    telemetry.cpu = optional_temperature(*w, 0x101);
                    telemetry.gpu = optional_temperature(*w, 0xa01);
                    telemetry.system = optional_temperature(*w, 0x301);
                }
            } catch (...) {
                w.reset();
            }
            return 7;
        }
        connect();
        // Selected readings are the only ones needed by the controller. Display-only reads cannot stop it.
        const auto a = ((target & 1u) || visible) ? optional_temperature(*w, 0x101) : 0u;
        const auto b = ((target & 2u) || visible) ? optional_temperature(*w, 0xa01) : 0u;
        telemetry.cpu = a;
        telemetry.gpu = b;
        const unsigned wanted = thermal_model::available_channels(target, a, b);
        const auto now = GetTickCount64();
        const bool due = now >= next_curve;
        if (sent_cpu)
            cpu.last = *sent_cpu;
        if (sent_gpu)
            gpu.last = *sent_gpu;
        const auto c = (wanted & 1u) ? cpu.sample(a) : 0u;
        const auto g = (wanted & 2u) ? gpu.sample(b) : 0u;
        bool change_cpu = (wanted & 1u) && (!sent_cpu || thermal_model::write_due(c, *sent_cpu, due));
        bool change_gpu = (wanted & 2u) && (!sent_gpu || thermal_model::write_due(g, *sent_gpu, due));
        const bool transition = !mode_known || wanted != mask;
        if (transition) {
            // A partial command may leave the other channel unchanged; release previous manual mode first.
            if (thermal_model::release_manual(mask, wanted) || (!mode_known && wanted != 3)) {
                // When removing a manual channel, release both before restoring the remaining one.
                // Keep the previously validated settling time only for an actual release.
                if (mask || behavior() != 0x41) {
                    modified = true;
                    request_auto();
                    if (wanted)
                        Sleep(100);
                }
                clear();
                change_cpu = (wanted & 1u) != 0;
                change_gpu = (wanted & 2u) != 0;
            }
            mode_known = true;
        }
        if (change_cpu)
            write(predator::ManualFan::Cpu, c, sent_cpu);
        if (change_gpu)
            write(predator::ManualFan::Gpu, g, sent_gpu);
        if (transition && wanted) {
            modified = true;
            call(*w, L"SetGamingFanBehavior", predator::fan_manual_command(fan(wanted)), true);
            mask = wanted;
        }
        if (sent_cpu) {
            cpu.last = *sent_cpu;
            cpu.initialized = true;
            telemetry.cpu_percent = *sent_cpu;
        }
        if (sent_gpu) {
            gpu.last = *sent_gpu;
            gpu.initialized = true;
            telemetry.gpu_percent = *sent_gpu;
        }
        waiting = wanted == 0 && target != 0;
        if (due || !next_curve)
            next_curve = now + interval;
        if (visible && view_visible())
            telemetry.system = optional_temperature(*w, 0x301);
        return !target ? 7 : waiting ? 4 : wanted != target ? 6 : 0;
    }

    bool transient_failure() noexcept {
        telemetry = {};
        if (auto_attempt_failed)
            return false;
        if (waiting && !modified) {
            w.reset();
            return true;
        }
        if (!modified)
            modified = true;
        if (!recover())
            return false;
        waiting = true;
        w.reset();
        return true;
    }

    bool recover() noexcept {
        if (!modified)
            return true;
        try {
            predator::OperationLock lock;
            w.reset();
            connect();
            request_auto();
            clear();
            mode_known = true;
            return true;
        } catch (...) {
            w.reset();
            return false;
        }
    }
};

struct Receiver {
    HANDLE event{};
    Controller *control{};
    bool failed = false, wake = false;
};

inline LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE)
        SetWindowLongPtrW(h, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams));
    auto r = reinterpret_cast<Receiver *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (r) {
        if (m == channel_message && w <= 3 && r->control) {
            r->control->channels(static_cast<unsigned>(w));
            r->wake = true;
            return 0;
        }
        if (m == view_message) {
            if (r->control && r->control->idle())
                r->wake = true;
            return 0;
        }
        if (m == WM_QUERYENDSESSION)
            return TRUE;
        if (m == WM_ENDSESSION && w) {
            SetEvent(r->event);
            if (!r->failed && r->control && !r->control->recover())
                r->failed = true;
            return 0;
        }
        if (m == WM_CLOSE) {
            SetEvent(r->event);
            return 0;
        }
    }
    return DefWindowProcW(h, m, w, l);
}

inline bool wait_until(Receiver &receiver, DWORD delay) {
    const auto stop_event = receiver.event;
    const bool indefinite = delay == INFINITE;
    auto deadline = GetTickCount64() + delay;
    for (;;) {
        if (WaitForSingleObject(stop_event, 0) != WAIT_TIMEOUT)
            return false;
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT)
                return false;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (receiver.wake) {
            receiver.wake = false;
            return true;
        }
        const auto now = GetTickCount64();
        if (!indefinite && now >= deadline)
            return true;
        auto r = MsgWaitForMultipleObjectsEx(1, &stop_event,
                                             indefinite ? INFINITE : static_cast<DWORD>(deadline - now),
                                             QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (r == WAIT_TIMEOUT)
            return true;
        if (r != WAIT_OBJECT_0 + 1)
            return false;
    }
}

inline int run(HINSTANCE inst) {
    Handle event, gate, clean;
    HWND hwnd = nullptr;
    int result = 2;
    WPARAM final_status = 2;
    try {
        gate.h = CreateMutexW(nullptr, FALSE, predator_ipc::thermal_gate);
        if (!gate.h || GetLastError() == ERROR_ALREADY_EXISTS)
            return 2;
        event.h = CreateEventW(nullptr, TRUE, FALSE, stop_name);
        clean.h = CreateEventW(nullptr, TRUE, FALSE, predator_ipc::thermal_clean);
        if (!event.h || !clean.h)
            throw std::runtime_error("Thermal events");
        ResetEvent(event.h);
        ResetEvent(clean.h);
        auto settings = preferences_store::load().thermal;
        auto p = settings.slots[settings.selected];
        predator::ComSession com;
        Controller control(p);
        Receiver receiver{event.h, &control};
        WNDCLASSW wc{};
        wc.hInstance = inst;
        wc.lpfnWndProc = proc;
        wc.lpszClassName = window_name;
        if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            throw std::runtime_error("Thermal window class");
        hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, window_name, L"", WS_POPUP, 0, 0, 0, 0,
                               nullptr, nullptr, inst, &receiver);
        if (!hwnd)
            throw std::runtime_error("Thermal window");
        // Optional one-shot recovery if the resident already exists, not a launch condition.
        if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr)) {
            DWORD_PTR ack = 0;
            SendMessageTimeoutW(host, predator_ipc::thermal_watch_message, GetCurrentProcessId(),
                                reinterpret_cast<LPARAM>(hwnd), SMTO_ABORTIFHUNG | SMTO_BLOCK, 500, &ack);
        }
        WPARAM status = 99;
        bool failed = false;
        try {
            while (WaitForSingleObject(event.h, 0) == WAIT_TIMEOUT) {
                WPARAM next = 0;
                try {
                    next = control.sample(view_visible());
                } catch (...) {
                    if (!control.transient_failure()) {
                        receiver.failed = true;
                        break;
                    }
                    next = 4;
                }
                SetPropW(hwnd, telemetry_name,
                         reinterpret_cast<HANDLE>(thermal_model::pack(control.telemetry)));
                SetPropW(hwnd, timestamp_name, reinterpret_cast<HANDLE>(GetTickCount64()));
                if (next != status) {
                    SetPropW(hwnd, status_name, reinterpret_cast<HANDLE>(next + 1));
                    notify(next);
                    status = next;
                }
                if (!wait_until(receiver, control.idle()
                                              ? INFINITE
                                              : static_cast<DWORD>(thermal_model::safety_period_ms)))
                    break;
            }
        } catch (...) {
            failed = true;
        }
        const bool ok = !receiver.failed && control.recover();
        SetEvent(clean.h);
        result = ok ? (failed ? 2 : 0) : 3;
        final_status = static_cast<WPARAM>(result);
        receiver.control = nullptr;
        RemovePropW(hwnd, status_name);
        RemovePropW(hwnd, telemetry_name);
        RemovePropW(hwnd, timestamp_name);
        DestroyWindow(hwnd);
        hwnd = nullptr;
    } catch (...) {
        if (hwnd) {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            DestroyWindow(hwnd);
        }
        if (clean.h)
            SetEvent(clean.h);
    }
    gate.reset();
    notify(final_status);
    return result;
}
}
