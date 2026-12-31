#include "thermal_runtime.hpp"

namespace thermal_runtime {

WPARAM current_status() noexcept {
    auto h = FindWindowW(window_name, nullptr);
    auto v = h ? reinterpret_cast<UINT_PTR>(GetPropW(h, status_name)) : 0;
    return v ? v - 1 : 0;
}

Handle::~Handle() {
    reset();
}

void Handle::reset(HANDLE next) noexcept {
    if (h)
        CloseHandle(h);
    h = next;
}

void notify(WPARAM status) noexcept {
    if (auto h = FindWindowW(predator_ipc::gui_window, nullptr))
        PostMessageW(h, predator_ipc::thermal_state_message, status, 0);
}

bool stop() noexcept {
    Handle event;
    event.h = OpenEventW(EVENT_MODIFY_STATE, FALSE, stop_name);
    return event.h && SetEvent(event.h);
}

bool auto_start() noexcept {
    DWORD value = 0, size = sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\PredatorNative", L"ThermalAutoStart", RRF_RT_REG_DWORD, nullptr,
                 &value, &size);
    return value != 0;
}

bool launch() {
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

uint64_t call(const wchar_t *m, uint64_t v, bool write) {
    return predator::acer::gaming(predator::wmi::Lane::Cooling, m, v, write);
}

// Forces a fresh connection for the next thermal operation.
void reconnect() noexcept {
    try {
        predator::wmi::reset(predator::wmi::Lane::Cooling);
    } catch (...) {}
}

bool set_channels(unsigned mask) noexcept {
    auto h = FindWindowW(window_name, nullptr);
    return h && PostMessageW(h, channel_message, mask, 0);
}

bool reload_settings() noexcept {
    auto h = FindWindowW(window_name, nullptr);
    return h && PostMessageW(h, reload_message, 0, 0);
}

void request_view() noexcept {
    if (auto h = FindWindowW(window_name, nullptr))
        PostMessageW(h, view_message, 0, 0);
}

bool view_visible() noexcept {
    auto h = FindWindowW(predator_ipc::gui_window, nullptr);
    auto panel = h ? reinterpret_cast<HWND>(GetPropW(h, view_name)) : nullptr;
    return panel && IsWindowVisible(panel) && !IsIconic(h);
}

thermal_model::Telemetry current_telemetry(uint64_t *stamp) noexcept {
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

unsigned temperature(unsigned selector) {
    return predator::sensor_value(call(L"GetGamingSysInfo", selector), true).value_or(0);
}

unsigned optional_temperature(unsigned selector) noexcept {
    try {
        return temperature(selector);
    } catch (...) {
        return 0;
    }
}

predator::ManualFan Controller::fan(unsigned channels) {
    return channels == 1   ? predator::ManualFan::Cpu
           : channels == 2 ? predator::ManualFan::Gpu
                           : predator::ManualFan::Both;
}

unsigned Controller::behavior() {
    return static_cast<unsigned>(call(L"GetGamingFanBehavior", 9) >> 8);
}

void Controller::write(predator::ManualFan channel, unsigned v, std::optional<unsigned> &sent) {
    call(L"SetGamingFanSpeed", predator::fan_speed_command(channel, v), true);
    sent = v;
}

void Controller::request_auto() {
    call(L"SetGamingFanBehavior", 0x410009, true);
}

void Controller::clear() {
    mask = 0;
    sent_cpu.reset();
    sent_gpu.reset();
    goal_cpu.reset();
    goal_gpu.reset();
    cpu.initialized = gpu.initialized = false;
    next_curve = 0;
}

Controller::Controller(const thermal_model::Profile &p) : cpu{thermal_model::compile(p.cpu, p.quant), p.hysteresis},
      gpu{thermal_model::compile(p.gpu, p.quant), p.hysteresis},
      interval(static_cast<uint64_t>(p.seconds) * 1000), target(p.channels) {
    if (!thermal_model::valid(p))
        throw std::invalid_argument("Thermal profile");
    cpu.rise = gpu.rise = p.rise;
    ramp_up = p.ramp_up;
    ramp_down = p.ramp_down;
}

void Controller::resume() noexcept {
    reconnect();
    clear();
    mode_known = ready = false;
}

void Controller::release() noexcept {
    try {
        predator::OperationLock lock;
        reconnect();
        request_auto();
        clear();
    } catch (...) {}
}

bool Controller::idle() const noexcept {
    return target == 0;
}

void Controller::channels(unsigned value) noexcept {
    if (thermal_model::valid_channels(value))
        target = value;
}

void Controller::apply(const thermal_model::Profile &p) {
    if (!thermal_model::valid(p))
        throw std::invalid_argument("Thermal profile");
    thermal_model::Control next_cpu{thermal_model::compile(p.cpu, p.quant), p.hysteresis};
    thermal_model::Control next_gpu{thermal_model::compile(p.gpu, p.quant), p.hysteresis};
    next_cpu.rise = next_gpu.rise = p.rise;
    cpu = next_cpu;
    gpu = next_gpu;
    interval = static_cast<uint64_t>(p.seconds) * 1000;
    target = p.channels;
    ramp_up = p.ramp_up;
    ramp_down = p.ramp_down;
    next_curve = 0;
}

// 0 running, 4 no selected sensor, 6 partial, 7 both AUTO.
WPARAM Controller::sample(bool visible) {
    telemetry = {};
    if (!target && mode_known && !mask && !visible)
        return 7;
    predator::OperationLock lock;
    if (!target && mode_known && !mask) {
        if (visible) {
            telemetry.cpu = optional_temperature(0x101);
            telemetry.gpu = optional_temperature(0xa01);
            telemetry.system = optional_temperature(0x301);
        }
        return 7;
    }
    // Selected readings are the only ones needed by the controller. Display-only reads cannot stop it.
    // Antes de tocar los ventiladores se comprueban las dos.
    const bool need_cpu = (target & 1u) || visible || !ready;
    const auto a = need_cpu ? optional_temperature(0x101) : 0u;
    auto b = ((target & 2u) || visible || !ready) ? optional_temperature(0xa01) : 0u;
    telemetry.cpu = a;
    telemetry.gpu = b;
    // Sin lectura de GPU, su curva sigue a la temperatura de la CPU; vuelve a la GPU en cuanto responde.
    if (((target & 2u) || !ready) && !thermal_model::valid_temperature(b))
        b = need_cpu ? a : optional_temperature(0x101);
    if (!ready) {
        if (!thermal_model::valid_temperature(a) || !thermal_model::valid_temperature(b)) {
            if (visible && view_visible())
                telemetry.system = optional_temperature(0x301);
            return target ? 4 : 7;
        }
        ready = true;
    }
    // Un canal manual sin ninguna lectura conserva su última velocidad.
    const bool hold_cpu =
        (target & 1u) && !thermal_model::valid_temperature(a) && (mask & 1u) && sent_cpu;
    const bool hold_gpu =
        (target & 2u) && !thermal_model::valid_temperature(b) && (mask & 2u) && sent_gpu;
    const unsigned wanted =
        thermal_model::available_channels(target, a, b) | (hold_cpu ? 1u : 0u) | (hold_gpu ? 2u : 0u);
    const auto now = GetTickCount64();
    const bool due = now >= next_curve;
    // El filtro y la histéresis comparan con la velocidad pedida, no con la que va subiendo.
    if (goal_cpu)
        cpu.last = *goal_cpu;
    if (goal_gpu)
        gpu.last = *goal_gpu;
    const auto c = !(wanted & 1u) ? 0u : hold_cpu ? *sent_cpu : cpu.sample(a);
    const auto g = !(wanted & 2u) ? 0u : hold_gpu ? *sent_gpu : gpu.sample(b);
    if ((wanted & 1u) && (hold_cpu || !goal_cpu || thermal_model::write_due(c, *goal_cpu, due)))
        goal_cpu = c;
    if ((wanted & 2u) && (hold_gpu || !goal_gpu || thermal_model::write_due(g, *goal_gpu, due)))
        goal_gpu = g;
    // Un paso de rampa por segundo aunque un mensaje despierte antes al bucle.
    const bool step = now - ramp_tick >= 900;
    if (step)
        ramp_tick = now;
    auto next_value = [&](const std::optional<unsigned> &sent, unsigned goal) {
        if (!sent)
            return goal;
        if ((goal > *sent ? ramp_up : ramp_down) && !step)
            return *sent;
        return thermal_model::ramp(*sent, goal, ramp_up, ramp_down);
    };
    auto out_c = (wanted & 1u) ? next_value(sent_cpu, *goal_cpu) : 0u;
    auto out_g = (wanted & 2u) ? next_value(sent_gpu, *goal_gpu) : 0u;
    bool change_cpu = (wanted & 1u) && (!sent_cpu || out_c != *sent_cpu);
    bool change_gpu = (wanted & 2u) && (!sent_gpu || out_g != *sent_gpu);
    const bool transition = !mode_known || wanted != mask;
    if (transition) {
        // A partial command may leave the other channel unchanged; release previous manual mode first.
        if (thermal_model::release_manual(mask, wanted) || (!mode_known && wanted != 3)) {
            // When removing a manual channel, release both before restoring the remaining one.
            // Keep the previously validated settling time only for an actual release.
            if (mask || behavior() != 0x41) {
                request_auto();
                if (wanted)
                    Sleep(100);
            }
            clear();
            change_cpu = (wanted & 1u) != 0;
            change_gpu = (wanted & 2u) != 0;
            if (change_cpu)
                goal_cpu = out_c = c;
            if (change_gpu)
                goal_gpu = out_g = g;
        }
        mode_known = true;
    }
    if (change_cpu)
        write(predator::ManualFan::Cpu, out_c, sent_cpu);
    if (change_gpu)
        write(predator::ManualFan::Gpu, out_g, sent_gpu);
    if (transition && wanted) {
        call(L"SetGamingFanBehavior", predator::fan_manual_command(fan(wanted)), true);
        mask = wanted;
    }
    if (sent_cpu) {
        cpu.last = goal_cpu.value_or(*sent_cpu);
        cpu.initialized = true;
        telemetry.cpu_percent = *sent_cpu;
    }
    if (sent_gpu) {
        gpu.last = goal_gpu.value_or(*sent_gpu);
        gpu.initialized = true;
        telemetry.gpu_percent = *sent_gpu;
    }
    waiting = wanted == 0 && target != 0;
    if (due || !next_curve)
        next_curve = now + interval;
    if (visible && view_visible())
        telemetry.system = optional_temperature(0x301);
    return !target ? 7 : waiting ? 4 : wanted != target ? 6 : 0;
}

// Sin AUTO: se conserva el último valor y se reintenta con una conexión nueva.
void Controller::transient_failure() noexcept {
    telemetry = {};
    reconnect();
}

LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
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
        if (m == reload_message && r->control) {
            try {
                const auto settings = preferences_store::load().thermal;
                r->control->apply(settings.slots[settings.selected]);
                r->wake = true;
            } catch (...) {} // Keeps the profile already running.
            return 0;
        }
        if (m == view_message) {
            if (r->control && r->control->idle())
                r->wake = true;
            return 0;
        }
        if (m == WM_POWERBROADCAST && w == PBT_APMRESUMEAUTOMATIC && r->control) {
            r->resumed = r->wake = true;
            return TRUE;
        }
        if (m == WM_QUERYENDSESSION)
            return TRUE;
        if (m == WM_ENDSESSION && w) {
            SetEvent(r->event);
            return 0;
        }
        if (m == WM_CLOSE) {
            SetEvent(r->event);
            return 0;
        }
    }
    return DefWindowProcW(h, m, w, l);
}

bool wait_until(Receiver &receiver, DWORD delay) {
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

int run(HINSTANCE inst) {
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
                if (receiver.resumed) {
                    receiver.resumed = false;
                    // Se restaura solo con "Inicio auto"; si no, queda en AUTO.
                    if (!auto_start()) {
                        control.release();
                        break;
                    }
                    control.resume();
                }
                WPARAM next = 0;
                try {
                    next = control.sample(view_visible());
                } catch (...) {
                    control.transient_failure();
                    next = 5;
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
        SetEvent(clean.h);
        result = failed ? 2 : 0;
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
