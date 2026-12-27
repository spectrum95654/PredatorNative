#include "system/settings_panel/internal.hpp"

namespace settings_panel {
namespace detail {

const wchar_t *choice_name(unsigned i, int v) {
    if (!settings::valid(static_cast<Field>(i), v))
        return L"Sin verificar";
    switch (static_cast<Field>(i)) {
    case Field::Mux:
        return mux_choices[v];
    case Field::Battery:
        return battery_choices[v];
    case Field::Usb:
        return usb_choices[v];
    case Field::Overdrive:
    case Field::PostAnimation:
    case Field::WindowsLock:
        return display_choices[v];
    }
    return L"Sin verificar";
}

State read_one(Field f) {
    State s;
    try {
        switch (f) {
        case Field::Mux: {
            const auto m = read_mux();
            s.value = settings::mux_index(m.configured);
            s.writable = m.capabilities == 7;
            break;
        }
        case Field::Battery:
            s.value = read_battery_limit().limited() ? 1 : 0;
            s.writable = true;
            break;
        case Field::Usb:
            s.value = settings::usb_index(read_usb_charge());
            s.writable = true;
            break;
        case Field::Overdrive:
            s.value = read_overdrive() ? 1 : 0;
            s.writable = true;
            break;
        case Field::PostAnimation:
            s.value = read_post_animation() ? 1 : 0;
            s.writable = true;
            break;
        case Field::WindowsLock:
            s.value = read_windows_lock() ? 1 : 0;
            s.writable = true;
            break;
        }
    } catch (...) {
        s.value.reset();
        s.writable = false;
    }
    return s;
}

void write_one(Field f, int v) {
    if (!settings::valid(f, v))
        throw std::invalid_argument("Invalid setting");
    switch (f) {
    case Field::Mux:
        set_mux(settings::mux_mode(v));
        break;
    case Field::Battery:
        set_battery_limit(v == 1);
        break;
    case Field::Usb:
        set_usb_charge(settings::usb_mode(v));
        break;
    case Field::Overdrive:
        set_overdrive(v == 1);
        break;
    case Field::PostAnimation:
        set_post_animation(v == 1);
        break;
    case Field::WindowsLock:
        set_windows_lock(v == 1);
        break;
    }
}

std::wstring format_value(double value, const wchar_t *format) {
    wchar_t text[80]{};
    swprintf_s(text, 80, format, value);
    return text;
}

const wchar_t *calibration_text(CalibrationStatus s) {
    switch (s) {
    case CalibrationStatus::Unsupported:
        return L"No compatible";
    case CalibrationStatus::Inactive:
        return L"Disponible / inactiva";
    case CalibrationStatus::Active:
        return L"En curso";
    default:
        return L"Sin verificar";
    }
}

void read_telemetry(Result &r) {
    auto &t = r.telemetry;
    t.fill(L"—");
    BatteryHealth health{};
    BatteryTelemetry b{};
    r.calibration = CalibrationStatus::Unknown;
    try {
        const auto limit = read_battery_limit();
        r.calibration = battery_calibration_status(limit);
        r.state[static_cast<unsigned>(Field::Battery)] = {limit.limited() ? 1 : 0, true};
    } catch (...) {
        r.state[static_cast<unsigned>(Field::Battery)] = {};
    }
    t[settings::layout::calibration_index] = calibration_text(r.calibration);
    try {
        health = read_battery_health();
    } catch (...) {}
    try {
        b = read_battery_telemetry();
    } catch (...) {}
    if (b.designed_mwh && *b.designed_mwh && !health.designed_mwh)
        health.designed_mwh = *b.designed_mwh;
    if (b.full_mwh && *b.full_mwh && !health.full_mwh)
        health.full_mwh = *b.full_mwh;
    if (!health.health_percent && health.designed_mwh && *health.designed_mwh && health.full_mwh)
        health.health_percent =
            100.0 * static_cast<double>(*health.full_mwh) / static_cast<double>(*health.designed_mwh);
    if (auto level = battery_charge_percent(b))
        t[0] = format_value(*level, L"%.1f %%");
    if (health.health_percent) {
        t[1] = format_value(*health.health_percent, L"%.1f %%");
        t[2] = format_value((std::max)(0.0, 100.0 - *health.health_percent), L"%.1f %%");
    }
    if (b.cycles)
        t[3] = std::to_wstring(*b.cycles);
    if (b.temperature_c)
        t[4] = format_value(*b.temperature_c, L"%.1f °C");
    if (health.designed_mwh)
        t[5] = format_value(*health.designed_mwh / 1000.0, L"%.2f Wh");
    if (health.full_mwh)
        t[6] = format_value(*health.full_mwh / 1000.0, L"%.2f Wh");
    if (b.remaining_mwh)
        t[7] = format_value(*b.remaining_mwh / 1000.0, L"%.2f Wh");
    if (b.voltage_mv)
        t[8] = format_value(*b.voltage_mv / 1000.0, L"%.2f V");
    if (auto current = battery_current_a(b))
        t[9] = format_value(*current, L"%+.2f A");
    if (b.rate_mw)
        t[10] = format_value(*b.rate_mw / 1000.0, L"%+.2f W");
    if (b.flow)
        t[11] = *b.flow == BatteryFlow::Charging      ? L"Cargando"
                : *b.flow == BatteryFlow::Discharging ? L"Descargando"
                                                      : L"En reposo";
    if (b.ac_online) {
        if (b.flow)
            t[11] += L" / ";
        else
            t[11].clear();
        t[11] += *b.ac_online ? L"CA" : L"Batería";
    }
    if (!b.manufacturer.empty())
        t[12] = b.manufacturer;
}

void display_unknown(Result &r) {
    r.state[static_cast<unsigned>(Field::Overdrive)] = {};
    r.state[static_cast<unsigned>(Field::WindowsLock)] = {};
}

void decode_display(Result &r, uint64_t raw) {
    display_unknown(r);
    try {
        r.state[static_cast<unsigned>(Field::Overdrive)] = {decode_overdrive(raw) ? 1 : 0, true};
    } catch (...) {}
    try {
        r.state[static_cast<unsigned>(Field::WindowsLock)] = {decode_windows_lock(raw) ? 1 : 0, true};
    } catch (...) {}
}

void read_display(Result &r) {
    display_unknown(r);
    try {
        decode_display(r, read_display_profile_raw());
    } catch (...) {}
}

void run_work(int index, int requested, Result previous) {
    Result r = std::move(previous);
    r.write_failed = false;
    try {
        if (index == INITIAL_READ && !ui.read_initial.load(std::memory_order_acquire)) {
            r.initial_complete = false;
            ui.result = std::move(r);
            return;
        }
        OperationLock lock;
        if (index == INITIAL_READ) {
            r.initial_complete = false;
            for (unsigned i = 0; i < settings::count; ++i) {
                if (!ui.read_initial.load(std::memory_order_acquire)) {
                    ui.result = std::move(r);
                    return;
                }
                if (i == static_cast<unsigned>(Field::WindowsLock))
                    continue;
                if (i == static_cast<unsigned>(Field::Overdrive)) {
                    read_display(r);
                } else
                    r.state[i] = read_one(static_cast<Field>(i));
            }
            r.initial_complete = true;
        } else if (index == DISPLAY_READ) {
            if (ui.read_initial.load(std::memory_order_acquire))
                read_display(r);
        } else if (index == static_cast<int>(Field::WindowsLock)) {
            try {
                decode_display(r, set_windows_lock(requested != 0));
            } catch (...) {
                read_display(r);
            }
        } else if (index == CAL_WRITE) {
            r.cal_failed = false;
            try {
                if (requested &&
                    (profile_status().source != PowerSource::AC ||
                     battery_calibration_status(read_battery_limit()) != CalibrationStatus::Inactive))
                    throw std::runtime_error("Calibration requires original AC and inactive state");
                set_battery_calibration(requested != 0);
                r.calibration = requested ? CalibrationStatus::Active : CalibrationStatus::Inactive;
            } catch (...) {
                r.cal_failed = true;
                r.calibration = CalibrationStatus::Unknown;
            }
            r.telemetry[settings::layout::calibration_index] = calibration_text(r.calibration);
        } else if (index == BATTERY_READ) {
            read_telemetry(r);
        } else {
            const auto f = static_cast<Field>(index);
            const auto i = static_cast<unsigned>(index);
            try {
                write_one(f, requested);
                r.state[i] = {requested, true};
            } catch (...) {
                r.write_failed = true;
            }
        }
    } catch (...) {
        if (index == INITIAL_READ) {
            for (auto &s : r.state)
                s = State{};
            r.telemetry.fill(L"—");
            r.initial_complete = true;
        } else if (index == DISPLAY_READ || index == static_cast<int>(Field::WindowsLock)) {
            display_unknown(r);
        } else if (index == BATTERY_READ || index == CAL_WRITE) {
            r.cal_failed = index == CAL_WRITE;
            r.telemetry.fill(L"—");
            r.calibration = CalibrationStatus::Unknown;
            r.telemetry[settings::layout::calibration_index] = calibration_text(r.calibration);
        } else
            r.state[static_cast<unsigned>(index)] = State{};
    }
    ui.result = std::move(r);
}
}
}
