#include "thermal_panel.hpp"

namespace thermal_panel {

void Panel::collect() {
    auto p = profile();
    auto v = SendMessageW(minutes, CB_GETCURSEL, 0, 0), q = SendMessageW(quant, CB_GETCURSEL, 0, 0),
         h = SendMessageW(hysteresis, CB_GETCURSEL, 0, 0),
         r = SendMessageW(rise, CB_GETCURSEL, 0, 0),
         up = SendMessageW(ramp_up, CB_GETCURSEL, 0, 0), down = SendMessageW(ramp_down, CB_GETCURSEL, 0, 0);
    if (v < 0 || v >= static_cast<LRESULT>(thermal_model::intervals.size()) || q < 0 || q >= 4 || h < 0 ||
        h >= static_cast<LRESULT>(thermal_model::max_hysteresis) || r < 0 ||
        r >= static_cast<LRESULT>(thermal_model::rise_delays.size()) || up < 0 || down < 0)
        throw std::runtime_error("Thermal options");
    p.seconds = thermal_model::intervals[v];
    p.quant = thermal_model::quantizers[q];
    p.hysteresis = static_cast<unsigned>(h + 1);
    p.rise = thermal_model::rise_delays[r];
    p.ramp_up = static_cast<unsigned>(up);
    p.ramp_down = static_cast<unsigned>(down);
    if (!thermal_model::valid(p))
        throw std::runtime_error("Thermal profile");
    profile() = std::move(p);
}

void Panel::sync() {
    updating = true;
    SendMessageW(slot, CB_RESETCONTENT, 0, 0);
    for (unsigned i = 0; i < draft.slots.size(); ++i)
        append(slot, std::to_wstring(i + 1) + L". " + wide(draft.slots[i].name));
    SendMessageW(slot, CB_SETCURSEL, draft.selected, 0);
    SendMessageW(
        minutes, CB_SETCURSEL,
        std::find(thermal_model::intervals.begin(), thermal_model::intervals.end(), profile().seconds) -
            thermal_model::intervals.begin(),
        0);
    SendMessageW(
        quant, CB_SETCURSEL,
        std::find(thermal_model::quantizers.begin(), thermal_model::quantizers.end(), profile().quant) -
            thermal_model::quantizers.begin(),
        0);
    SendMessageW(hysteresis, CB_SETCURSEL, profile().hysteresis - 1, 0);
    SendMessageW(ramp_up, CB_SETCURSEL, profile().ramp_up, 0);
    SendMessageW(ramp_down, CB_SETCURSEL, profile().ramp_down, 0);
    SendMessageW(
        rise, CB_SETCURSEL,
        std::find(thermal_model::rise_delays.begin(), thermal_model::rise_delays.end(), profile().rise) -
            thermal_model::rise_delays.begin(),
        0);
    InvalidateRect(cpu_auto, nullptr, FALSE);
    InvalidateRect(gpu_auto, nullptr, FALSE);
    SetWindowTextW(profile_label, (wide(profile().name)).c_str());
    updating = false;
    sync_graph();
}

void Panel::reload() {
    if (panel && !active() && !starting) {
        draft = preferences_store::load().thermal;
        sync();
    }
}

void Panel::update_readings(thermal_model::Telemetry t) {
    if (thermal_model::pack(t) != thermal_model::pack(readings)) {
        readings = t;
        update_markers();
    }
}

void Panel::record(thermal_model::Telemetry t, uint64_t stamp) {
    if (!history || !stamp || stamp <= last_stamp)
        return;
    last_stamp = stamp;
    history->add(0, stamp, t.cpu);
    history->add(1, stamp, t.gpu);
    history->add(2, stamp, t.system);
    if (history_view)
        InvalidateRect(graph, nullptr, FALSE);
}

void Panel::tick() {
    if (!visible()) {
        KillTimer(panel, monitor_timer);
        monitor_armed = false;
        return;
    }
    const bool running = active();
    if (monitor.joinable() && monitor.done()) {
        try {
            monitor.join();
            auto t = *monitor_result;
            if (!running && !monitor_discard) {
                update_readings(t);
                record(t, GetTickCount64());
            }
            monitor_discard = false;
        } catch (...) {
            if (!running && !monitor_discard) {
                update_readings({});
                record({}, GetTickCount64());
            }
            monitor_discard = false;
        }
    }
    if (running) {
        uint64_t stamp = 0;
        auto t = thermal_runtime::current_telemetry(&stamp);
        update_readings(t);
        record(t, stamp);
        if (!stamp && history && history->gap(GetTickCount64()) && history_view)
            InvalidateRect(graph, nullptr, FALSE);
        if (profile().channels == 0)
            thermal_runtime::request_view();
        return;
    }
    if (starting || monitor.joinable() || GetTickCount64() < next_monitor)
        return;
    next_monitor = GetTickCount64() + 2000;
    // OFF: a short, read-only job, never a second reader while the thermal worker owns WMI.
    try {
        monitor_result = std::make_shared<thermal_model::Telemetry>();
        // Captures no panel state, so the panel may be destroyed while it runs.
        monitor = predator::wmi::post(predator::wmi::TaskQueue::Telemetry, [view = panel,
                                                                          result = monitor_result] {
            try {
                predator::OperationLock lock;
                if (active() || !IsWindowVisible(view) || IsIconic(GetParent(view)))
                    return;
                result->cpu = thermal_runtime::optional_temperature(0x101);
                if (!active() && IsWindowVisible(view) && !IsIconic(GetParent(view)))
                    result->gpu = thermal_runtime::optional_temperature(0xa01);
                if (!active() && IsWindowVisible(view) && !IsIconic(GetParent(view)))
                    result->system = thermal_runtime::optional_temperature(0x301);
            } catch (...) {}
        });
    } catch (...) {}
}

void Panel::show(bool on) {
    if (panel) {
        auto parent = GetParent(panel);
        if (on) {
            if (monitor_armed && GetPropW(parent, thermal_runtime::view_name) == panel)
                return;
            SetPropW(parent, thermal_runtime::view_name, panel);
            refresh_state();
            update_view();
            ShowWindow(panel, SW_SHOW);
            update_hint(active());
            if (!last_status.empty())
                ui_status::show(panel, last_status.c_str());
            monitor_armed = SetTimer(panel, monitor_timer, 1000, nullptr) != 0;
            if (visible())
                tick();
        } else {
            if (!monitor_armed && GetPropW(parent, thermal_runtime::view_name) != panel)
                return;
            KillTimer(panel, monitor_timer);
            monitor_armed = false;
            monitor_discard = monitor.joinable();
            RemovePropW(parent, thermal_runtime::view_name);
            ShowWindow(panel, SW_HIDE);
            if (history)
                history->gap(GetTickCount64());
            update_readings({});
        }
    }
}

void Panel::refresh_state() {
    const bool running = active();
    auto code = running ? thermal_runtime::current_status() : 0;
    status_text(running ? (code == 4   ? L"Sin telemetría válida; AUTO temporal."
                           : code == 5 ? L"Falló la comunicación; reintentando."
                           : code == 6 ? L"Control parcial: canal sin telemetría en AUTO."
                           : code == 7 ? L"CPU y GPU en AUTO."
                                       : L"")
                        : L"");
    EnableWindow(toggle, !starting);
    for (auto h : {slot, minutes, quant, hysteresis, rise, ramp_up, ramp_down, save})
        EnableWindow(h, !starting); // Also editable while running.
    gdi_engine::set_curve_editor_editable(graph, !starting);
    for (auto h : {cpu_auto, gpu_auto}) {
        EnableWindow(h, !starting);
        InvalidateRect(h, nullptr, FALSE);
    }
    update_hint(running);
    SetWindowTextW(profile_label, (wide(profile().name)).c_str());
    InvalidateRect(toggle, nullptr, FALSE);
}

void Panel::state_changed(WPARAM code) {
    starting = false;
    refresh_state();
    if (code == 2)
        status_text(L"Control detenido o no iniciado. Revisa la comunicación WMI.");
    if (visible())
        update_readings(active() ? thermal_runtime::current_telemetry() : thermal_model::Telemetry{});
}

void Panel::finish_name(bool commit) {
    if (!IsWindowVisible(name))
        return;
    try {
        if (commit) {
            auto n = utf8(name);
            if (!thermal_model::valid_name(n))
                throw std::runtime_error("Name");
            profile().name = std::move(n);
        }
    } catch (...) {
        status_text(L"Nombre no válido.");
    }
    ShowWindow(name, SW_HIDE);
    ShowWindow(slot, SW_SHOW);
    sync();
    SetFocus(slot);
}
}
