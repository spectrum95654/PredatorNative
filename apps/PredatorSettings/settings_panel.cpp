#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(                                                                                             \
    linker,                                                                                                  \
    "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <atomic>
#include <algorithm>
#include <cwchar>
#include <optional>
#include <string>
#include <thread>
#include <stdexcept>
#include <utility>
#include <vector>
#include "settings_model.hpp"
#include "system_info.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/cards.hpp>
#include <nexus/services/osd_preference.hpp>
#endif
#include "ui_status.hpp"
#include "predator/mux.hpp"
#include "predator/battery.hpp"
#include "predator/usb.hpp"
#include "predator/display.hpp"
#include "predator/platform.hpp"
#include "predator/profiles.hpp"
#include <GDIPopup.hpp>
#include "calibration_dialog.hpp"
#include "predator/wmi.hpp"
using namespace predator;
using settings::Field;

namespace settings_panel {
namespace {
using namespace predator::settings::control_ids;
constexpr int SELECT = select_base, BATTERY_EXPAND = battery_expand, CAL_START = cal_start,
              CAL_CANCEL = cal_cancel, CAL_YES = cal_yes, CAL_NO = cal_no, PREFS_EXPAND = prefs_expand,
              HARDWARE_INFO = hardware_info;
constexpr int INITIAL_READ = -1, BATTERY_READ = -2, CAL_WRITE = -5, DISPLAY_READ = -6;
constexpr std::array<const wchar_t *, settings::layout::telemetry_count> battery_names{
    L"Nivel de carga", L"Salud de la batería", L"Desgaste",         L"Ciclos de carga",
    L"Temperatura",    L"Capacidad de diseño", L"Capacidad máxima", L"Energía restante",
    L"Tensión",        L"Corriente",           L"Potencia",         L"Alimentación",
    L"Fabricante",     L"Calibración"};
constexpr std::array<const wchar_t *, settings::count> names{
    L"Modo gráfico (MUX)",    L"Límite de carga al 80 %",      L"Carga USB (equipo apagado)",
    L"Overdrive de pantalla", L"Animación de arranque (POST)", L"Bloquear tecla Windows"};
constexpr const wchar_t *mux_choices[] = {L"Optimus", L"Solo NVIDIA", L"Automático"};
constexpr const wchar_t *battery_choices[] = {L"100 %", L"80 %"};
constexpr const wchar_t *usb_choices[] = {L"Desactivado", L"10 %", L"20 %", L"30 %"};
constexpr const wchar_t *display_choices[] = {L"Desactivado", L"Activado"};

struct State {
    std::optional<int> value;
    bool writable = false;
};

struct Result {
    std::array<State, settings::count> state{};
    std::array<std::wstring, settings::layout::telemetry_count> telemetry{};
    CalibrationStatus calibration = CalibrationStatus::Unknown;
    bool initial_complete = false, cal_failed = false, write_failed = false;
};

struct Row {
    HWND selection{};
};

struct Ui {
    std::array<Row, settings::count> rows{};
    HWND battery_button{};
    std::array<HWND, settings::layout::telemetry_count> values{};
    std::vector<HWND> battery_children;
    HFONT font{}, heading{}, help{};
    int dpi = 96;
    HWND panel{};
    std::thread worker;
    Result result{}, shown{};
    int task = -1;
    bool ready = false, closing = false, available = false, active = false, initial_started = false,
         expanded = false;
    settings::BatteryRefresh refresh;
    bool display_pending = false;
    std::atomic<bool> read_initial{false};
    bool battery_created = false;
    HWND cal_label{}, cal_start{}, cal_cancel{};
    bool prefs_open = false, hardware_open = true;
    HWND hardware_card{};
    system_info::Info hardware;
    int battery_children_offset = 0;
    HWND prefs_header{};
#ifdef PREDATOR_NEXUS_SHARED
    HWND osd_label{},osd_toggle{};
#endif
    std::array<HWND, 3> prefs_buttons{};
    int cal_confirm = 0;
    HWND cal_note{}, cal_yes{}, cal_no{};

    bool busy() const noexcept {
        return worker.joinable();
    }
} ui;

int px(int n) {
    return MulDiv(n, ui.dpi, 96);
}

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

HWND control(HWND h, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int height,
             int id = 0, DWORD ex = 0) {
    if (lstrcmpiW(cls, L"STATIC") == 0 && height <= 30)
        style |= SS_CENTERIMAGE;
    auto c = dark_ui::create_control(
        ex, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(height), h,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!c)
        throw std::runtime_error("System control creation failed, ID=" + std::to_string(id));
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
    gdi_engine::attach_native_control(c, cls, style);
    return c;
}

int selected(unsigned i) {
    return static_cast<int>(SendMessageW(ui.rows[i].selection, CB_GETCURSEL, 0, 0));
}

bool is_switch(unsigned i) {
    return i == 1 || i == 3 || i == 4 || i == 5;
}

void maybe_read();

void calibration_controls() {
    if (!ui.battery_created)
        return;
    const auto state = ui.shown.calibration;
    const bool ready = ui.active && ui.expanded && !ui.closing && !ui.busy() && ui.available;
    SetWindowTextW(ui.cal_label, state == CalibrationStatus::Active
                                     ? L"Mantén el cargador conectado y evita la suspensión."
                                     : L"Se recomienda mantener conectado el Cargador CA.");
    EnableWindow(ui.cal_start, ready && state == CalibrationStatus::Inactive);
    EnableWindow(ui.cal_cancel, ready && state == CalibrationStatus::Active);

    for (auto c : {ui.cal_note, ui.cal_yes, ui.cal_no})
        if (c)
            ShowWindow(c, ui.expanded && ui.cal_confirm ? SW_SHOW : SW_HIDE);
    if (ui.cal_yes)
        EnableWindow(ui.cal_yes, ready && ui.cal_confirm);
    if (ui.cal_no)
        EnableWindow(ui.cal_no, ui.cal_confirm != 0);
}

void enable_controls() {
    const bool blocked = ui.busy() || ui.closing || !ui.available || !ui.active;
    for (unsigned i = 0; i < settings::count; ++i) {
        auto &row = ui.rows[i];
        const auto &state = ui.shown.state[i];
        const bool known = state.value.has_value();
        ShowWindow(row.selection, known ? SW_SHOW : SW_HIDE);
        EnableWindow(row.selection, known && !blocked && state.writable);
    }
    calibration_controls();
    for (auto c : ui.prefs_buttons)
        if (c)
            EnableWindow(c, !blocked);
}

void populate(int index) {
    for (unsigned i = 0; i < settings::count; ++i) {
        if (index >= 0 && static_cast<unsigned>(index) != i)
            continue;
        const auto &state = ui.shown.state[i];
        auto c = ui.rows[i].selection;
        if (is_switch(i)) {
            SetWindowTextW(c, state.value ? choice_name(i, *state.value) : L"");
            InvalidateRect(c, nullptr, TRUE);
        } else
            SendMessageW(c, CB_SETCURSEL, state.value ? *state.value : -1, 0);
    }
    for (unsigned i = 0; i < ui.values.size(); ++i)
        if (ui.values[i])
            SetWindowTextW(ui.values[i],
                           ui.shown.telemetry[i].empty() ? L"—" : ui.shown.telemetry[i].c_str());
}

void draw_switch(const DRAWITEMSTRUCT &d) {
    const auto v = ui.shown.state[d.CtlID - SELECT].value;
    gdi_engine::paint_host_toggle(d, v.value_or(0) != 0, v.has_value());
}

void start(int index, int requested = 0) {
    if (ui.busy() || ui.closing || !ui.available || (index >= 0 && !ui.active) ||
        ((index == BATTERY_READ || index == CAL_WRITE) && (!ui.active || !ui.expanded)))
        return;
    if (index >= 0) {
        if (index >= static_cast<int>(settings::count))
            return;
        const auto &s = ui.shown.state[static_cast<unsigned>(index)];
        if (!settings::can_apply(static_cast<Field>(index), s.value, requested, false, s.writable))
            return;
    }
    ui.task = index;
    try {
        ui.worker = std::thread(run_work, index, requested, ui.shown);
    } catch (...) {
        ui.task = -1;
        throw;
    }
    if (index >= 0)
        populate(index);
    enable_controls();
    SendMessageW(GetParent(ui.panel), work_started_message, 0, 0);
}

void finish_impl() {
    ui.worker.join();
    const int index = ui.task;
    ui.task = -1;
    ui.shown = std::move(ui.result);
    if (index == INITIAL_READ && !ui.shown.initial_complete)
        ui.initial_started = false;
    if (!ui.closing) {
        populate(index == static_cast<int>(Field::WindowsLock) ? DISPLAY_READ : index);
        if (ui.shown.write_failed)
            ui_status::show(ui.panel, L"No se pudo confirmar el ajuste solicitado.");
        if (index == CAL_WRITE && ui.shown.cal_failed)
            ui_status::show(ui.panel, L"No se pudo confirmar la operación de calibración.");
    }
    if (!ui.closing)
        enable_controls();
}

constexpr int hardware_collapsed = 30, hardware_expanded = 222;

int hardware_height() {
    return ui.hardware_open ? hardware_expanded : hardware_collapsed;
}

int hardware_extra() {
    return hardware_height() + settings::layout::vertical_gap;
}

int extra_height() {
    int osd_height=0;
#ifdef PREDATOR_NEXUS_SHARED
    if(ui.prefs_open)osd_height=36;
#endif
    return osd_height + hardware_extra() + settings::layout::system_extra(ui.prefs_open, ui.expanded && ui.cal_confirm);
}

void draw_hardware(const DRAWITEMSTRUCT &d) {
    const auto &a = ui.hardware;
    using namespace gdi_engine;
    const auto model = system_info::known(a.model), cpu = system_info::known(a.cpu),
               topology = system_info::known(a.topology),
               cache = L"Caché L1 + L2 + L3: " + system_info::known(a.cache),
               frequency = L"Máx. CPUID: " + system_info::known(a.frequency);
    std::array<std::wstring, 6> values{system_info::known(a.ram),  system_info::known(a.display),
                                       system_info::known(a.bios), system_info::known(a.windows),
                                       system_info::known(a.gpu1), system_info::known(a.gpu2)};
    if (!a.board.empty())
        values[2] += L" · " + a.board;
    HardwareSummaryData data;
    data.model = model.c_str();
    data.cpu = cpu.c_str();
    data.topology = topology.c_str();
    data.cache = cache.c_str();
    data.frequency = frequency.c_str();
    data.cores = a.cores;
    data.performance_cores = a.p;
    data.efficiency_cores = a.e;
    data.expanded = ui.hardware_open;
    data.cells = {{{Glyph::Memory, L"Memoria RAM", values[0].c_str()},
                   {Glyph::Monitor, L"Pantalla", values[1].c_str()},
                   {Glyph::Report, L"BIOS / placa base", values[2].c_str()},
                   {Glyph::System, L"Sistema operativo", values[3].c_str()},
                   {Glyph::Graphics, L"Gráficos 1", values[4].c_str()},
                   {Glyph::Graphics, L"Gráficos 2", values[5].c_str()}}};
#ifdef PREDATOR_NEXUS_SHARED
    nexus::ui::hardware_card(d,ui.dpi,ui.font,data);
#else
    paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
        paint_hardware_summary(item.hDC, item.rcItem, ui.dpi, control_theme_for_window(item.hwndItem),
                               ui.font, data);
    });
#endif
}

void update_section_icons() {
    auto battery = dark_ui::action_presentation<dark_ui::PG::ActionBattery>();
    auto prefs = dark_ui::action_presentation<dark_ui::PG::ActionGear>();
    battery.trailing_painter = ui.expanded ? gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronUp>
                                           : gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronDown>;
    prefs.trailing_painter = ui.prefs_open ? gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronUp>
                                           : gdi_engine::predator_action_icon<dark_ui::PG::ExtraChevronDown>;
    gdi_engine::set_action_presentation(ui.battery_button, battery);
    gdi_engine::set_action_presentation(ui.prefs_header, prefs);
}

void layout_sections(HWND h) {
    const int offset = hardware_extra();
    const int pref = settings::layout::prefs_top(ui.expanded) + offset;
    auto place = [&](HWND c, int x, int y) {
        SetWindowPos(c, nullptr, px(x), px(y), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    };
    SetWindowPos(ui.hardware_card, nullptr, px(16), px(settings::layout::battery_header_y), px(586),
                 px(hardware_height()), SWP_NOZORDER | SWP_NOACTIVATE);
    place(ui.battery_button, 16, settings::layout::battery_header_y + offset);
    if (ui.battery_created && ui.battery_children_offset != offset) {
        const int delta = px(offset) - px(ui.battery_children_offset);
        for (auto c : ui.battery_children) {
            RECT r{};
            GetWindowRect(c, &r);
            MapWindowPoints(nullptr, h, reinterpret_cast<POINT *>(&r), 2);
            SetWindowPos(c, nullptr, r.left, r.top + delta, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        ui.battery_children_offset = offset;
    }
    place(ui.prefs_header, 312, pref);
#ifdef PREDATOR_NEXUS_SHARED
    place(ui.osd_label,16,pref+108);
    place(ui.osd_toggle,562,pref+110);
    ShowWindow(ui.osd_label,ui.prefs_open?SW_SHOW:SW_HIDE);
    ShowWindow(ui.osd_toggle,ui.prefs_open?SW_SHOW:SW_HIDE);
#endif
    update_section_icons();
    for (unsigned i = 0; i < 3; ++i) {
        place(ui.prefs_buttons[i], i == 1 ? 315 : 16,
              pref +
                  (i == 2 ? 2 * (30 + settings::layout::vertical_gap) : 30 + settings::layout::vertical_gap));
        ShowWindow(ui.prefs_buttons[i], ui.prefs_open ? SW_SHOW : SW_HIDE);
    }
    SetWindowPos(h, nullptr, 0, 0, px(settings::layout::width),
                 px(settings::layout::panel_height(ui.expanded) + extra_height()),
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(GetParent(h), layout_changed_message, 0, 0);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void make_battery(HWND h);

void toggle_battery(HWND h) {
    if (!ui.expanded)
        make_battery(h);
    ui.cal_confirm = 0;
    ui.expanded = !ui.expanded;
    if (ui.expanded) {
        ui.prefs_open = false;
    }
    for (auto c : ui.battery_children)
        ShowWindow(c, ui.expanded ? SW_SHOW : SW_HIDE);
    enable_controls();
    InvalidateRect(ui.battery_button, nullptr, FALSE);
    layout_sections(h);
    if (ui.expanded) {
        ui.shown.calibration = CalibrationStatus::Unknown;
        ui.shown.telemetry[settings::layout::calibration_index] = calibration_text(ui.shown.calibration);
        populate(BATTERY_READ);
        calibration_controls();
        ui.refresh.request(ui.active);
        maybe_read();
    } else
        ui.refresh.cancel();
}

void make_battery(HWND h) {
    if (ui.battery_created)
        return;
    try {
        ui.battery_children.reserve(5 + 2 * settings::layout::telemetry_count);

        for (unsigned i = 0; i < battery_names.size(); ++i) {
            const int y =
                settings::layout::telemetry_top + static_cast<int>(i % 7) * settings::layout::telemetry_step;
            const int x = i < 7 ? 16 : 315;
            ui.battery_children.push_back(control(h, L"STATIC", battery_names[i], 0, x, y, 176, 20));
            ui.values[i] = control(h, L"STATIC", L"—", SS_RIGHT | SS_ENDELLIPSIS, x + 176, y, 111, 20);
            ui.battery_children.push_back(ui.values[i]);
        }
        auto cal_control = [&](const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w,
                               int height, int id = 0) {
            auto c = control(h, cls, text, style, x, y, w, height, id);
            ui.battery_children.push_back(c);
            return c;
        };
        ui.cal_label = cal_control(L"STATIC", L"Se recomienda mantener conectado el Cargador CA.", 0, 16,
                                   settings::layout::calibration_note_y, 586, 20);
        SendMessageW(ui.cal_label, WM_SETFONT, reinterpret_cast<WPARAM>(ui.help), TRUE);
        if (!gdi_engine::attach_painted_label(ui.cal_label, {true}))
            throw std::runtime_error("Calibration label");
        ui.cal_start = cal_control(L"BUTTON", L"Calibrar batería…", WS_TABSTOP, 16,
                                   settings::layout::calibration_buttons_y, 287, 28, CAL_START);
        ui.cal_cancel = cal_control(L"BUTTON", L"Cancelar calibración…", WS_TABSTOP, 315,
                                    settings::layout::calibration_buttons_y, 287, 28, CAL_CANCEL);
        ui.cal_note = cal_control(L"STATIC", L"", SS_LEFT | SS_NOPREFIX, 16,
                                  settings::layout::calibration_buttons_y + 32, 586, 40);
        ui.cal_yes = cal_control(L"BUTTON", L"Confirmar", WS_TABSTOP, 16,
                                 settings::layout::calibration_buttons_y + 76, 287, 28, CAL_YES);
        ui.cal_no = cal_control(L"BUTTON", L"Cancelar", WS_TABSTOP, 315,
                                settings::layout::calibration_buttons_y + 76, 287, 28, CAL_NO);
        gdi_engine::set_action_presentation(ui.cal_start,
                                            dark_ui::action_presentation<dark_ui::PG::ActionBattery>());
        gdi_engine::set_action_presentation(ui.cal_cancel,
                                            dark_ui::action_presentation<dark_ui::PG::ActionStop>());
        gdi_engine::set_action_presentation(ui.cal_yes,
                                            dark_ui::action_presentation<dark_ui::PG::ActionCheck>());
        gdi_engine::set_action_presentation(ui.cal_no,
                                            dark_ui::action_presentation<dark_ui::PG::ActionCancel>());
        for (auto c : ui.battery_children)
            ShowWindow(c, SW_HIDE);
        ui.battery_created = true;
        ui.battery_children_offset = 0;
    } catch (...) {
        for (auto c : ui.battery_children)
            DestroyWindow(c);
        ui.battery_children.clear();
        ui.values.fill(nullptr);
        ui.cal_label = ui.cal_start = ui.cal_cancel = nullptr;
        throw;
    }
}

void make_ui(HWND h) {
    for (unsigned i : {0u, 2u, 1u, 3u, 4u, 5u}) {
        const bool sw = is_switch(i);
        const int y = i == 0   ? settings::layout::mux_y
                      : i == 2 ? settings::layout::usb_y
                      : i == 1 ? settings::layout::battery_limit_y
                      : i == 3 ? settings::layout::overdrive_y
                      : i == 4 ? settings::layout::post_y
                               : settings::layout::windows_lock_y;
        const int x = (i == 2 || i == 3 || i == 4) ? 312 : 16;
        int label_width = 234;
        if (!sw) {
            auto dc = GetDC(h);
            if (dc) {
                auto old = SelectObject(dc, ui.font);
                SIZE z{};
                GetTextExtentPoint32W(dc, names[i], lstrlenW(names[i]), &z);
                SelectObject(dc, old);
                ReleaseDC(h, dc);
                label_width = MulDiv(z.cx, 96, ui.dpi) + 2;
            } else
                label_width = i == 0 ? 120 : 170;
        }
        control(h, L"STATIC", names[i], 0, x, y, label_width, sw ? 24 : 30);
        auto &row = ui.rows[i];
        if (sw)
            row.selection = control(h, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, x + 250, y + 2, 40, 20,
                                    SELECT + static_cast<int>(i));
        else {
            row.selection =
                control(h, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x + label_width + 6,
                        y, 290 - label_width - 6, 152, SELECT + static_cast<int>(i));
            for (int j = 0; j < (i == 0 ? 3 : 4); ++j)
                SendMessageW(row.selection, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(choice_name(i, j)));
        }
        ShowWindow(row.selection, SW_HIDE);
    }

    try {
        ui.hardware = system_info::read();
    } catch (...) {
        ui.hardware = {};
    }
    ui.hardware_card = control(h, L"BUTTON", L"Información del sistema", BS_OWNERDRAW | WS_TABSTOP, 16,
                               settings::layout::battery_header_y, 586, hardware_height(), HARDWARE_INFO);
    ui.battery_button = control(h, L"BUTTON", L"Batería", WS_TABSTOP, 16, settings::layout::battery_header_y,
                                290, settings::layout::battery_header_height, BATTERY_EXPAND);
    ui.prefs_header = control(h, L"BUTTON", L"Preferencias", WS_TABSTOP, 312, 0, 290, 30, PREFS_EXPAND);
#ifdef PREDATOR_NEXUS_SHARED
    ui.osd_label=control(h,L"STATIC",L"Mostrar OSD al conectar o quitar el cargador",SS_CENTERIMAGE,16,0,530,26);
    ui.osd_toggle=control(h,L"BUTTON",L"OSD de alimentación",BS_OWNERDRAW|WS_TABSTOP,562,0,40,20,4081);
#endif
    ui.prefs_buttons[0] =
        control(h, L"BUTTON", L"Exportar configuración", WS_TABSTOP, 16, 0, 287, 30, prefs_export_id);
    ui.prefs_buttons[1] =
        control(h, L"BUTTON", L"Importar configuración", WS_TABSTOP, 315, 0, 287, 30, prefs_import_id);
    ui.prefs_buttons[2] = control(h, L"BUTTON", L"Restaurar valores predeterminados", WS_TABSTOP, 16, 0, 586,
                                  30, prefs_first_id);
    gdi_engine::set_action_presentation(ui.prefs_buttons[0],
                                        dark_ui::action_presentation<dark_ui::PG::ActionExport>());
    gdi_engine::set_action_presentation(ui.prefs_buttons[1],
                                        dark_ui::action_presentation<dark_ui::PG::ActionImport>());
    gdi_engine::set_action_presentation(ui.prefs_buttons[2],
                                        dark_ui::action_presentation<dark_ui::PG::ActionReset>());
    for (auto header : {ui.battery_button, ui.prefs_header})
        SendMessageW(header, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
    ui.ready = true;
    layout_sections(h);
    enable_controls();
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    try {
        switch (msg) {
        case WM_CREATE:
            make_ui(h);
            return 0;
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            return dark_ui::colors(msg, w, l);
        case WM_COMMAND: {
            if (ui.ready && !ui.closing && ui.active) {
                int id = LOWORD(w);
#ifdef PREDATOR_NEXUS_SHARED
                if(id==4081 && HIWORD(w)==BN_CLICKED && ui.prefs_open){
                    const auto key=nexus::preferences::predator_key;
                    if(!nexus::preferences::save_charger_osd(key,!nexus::preferences::charger_osd(key)))
                        ui_status::show(h,L"No se pudo guardar la preferencia del OSD");
                    InvalidateRect(ui.osd_toggle,nullptr,FALSE);
                    return 0;
                }
#endif
                if (id == HARDWARE_INFO && HIWORD(w) == BN_CLICKED) {
                    ui.hardware_open = !ui.hardware_open;
                    layout_sections(h);
                    return 0;
                }
                if (id == PREFS_EXPAND && HIWORD(w) == BN_CLICKED) {
                    ui.prefs_open = !ui.prefs_open;
                    if (ui.prefs_open) {
                        ui.cal_confirm = 0;
                        if (ui.expanded) {
                            ui.expanded = false;
                            ui.refresh.cancel();
                            for (auto c : ui.battery_children)
                                ShowWindow(c, SW_HIDE);
                            InvalidateRect(ui.battery_button, nullptr, FALSE);
                        }
                    }
                    layout_sections(h);
                    enable_controls();
                    return 0;
                }
                if ((id == prefs_export_id || id == prefs_import_id) && HIWORD(w) == BN_CLICKED &&
                    ui.prefs_open && !ui.busy() && ui.available)
                    return SendMessageW(GetParent(h), msg, w, l);
                if (id == prefs_first_id && HIWORD(w) == BN_CLICKED && ui.prefs_open && !ui.busy() &&
                    ui.available) {
                    ui.prefs_open = false;
                    layout_sections(h);
                    return SendMessageW(GetParent(h), msg, w, l);
                }
            }
            if (LOWORD(w) == timer_switch_id)
                return SendMessageW(GetParent(h), msg, w, l);
            if (LOWORD(w) == BATTERY_EXPAND && HIWORD(w) == BN_CLICKED && ui.ready && !ui.closing &&
                ui.active && reinterpret_cast<HWND>(l) == ui.battery_button) {
                toggle_battery(h);
                return 0;
            }
            if (!ui.ready || ui.closing || ui.busy() || !ui.available || !ui.active)
                return 0;
            const int id = LOWORD(w), code = HIWORD(w);
            auto source = reinterpret_cast<HWND>(l);
            if (ui.expanded && ui.battery_created && code == BN_CLICKED && source &&
                IsWindowEnabled(source)) {
                if ((id == CAL_START && source == ui.cal_start &&
                     ui.shown.calibration == CalibrationStatus::Inactive) ||
                    (id == CAL_CANCEL && source == ui.cal_cancel &&
                     ui.shown.calibration == CalibrationStatus::Active)) {
                    if (id == CAL_START) {
                        if (calibration_dialog::confirm(ui.cal_start, ui.font) && ui.active && !ui.closing &&
                            ui.expanded && ui.shown.calibration == CalibrationStatus::Inactive)
                            start(CAL_WRITE, 1);
                        return 0;
                    }
                    ui.cal_confirm = 2;
                    SetWindowTextW(ui.cal_note, L"¿Cancelar la calibración en curso?");
                    calibration_controls();
                    layout_sections(h);
                    return 0;
                }
                if (id == CAL_NO) {
                    ui.cal_confirm = 0;
                    calibration_controls();
                    layout_sections(h);
                    return 0;
                }
                if (id == CAL_YES && ui.cal_confirm) {
                    const int action = ui.cal_confirm;
                    ui.cal_confirm = 0;
                    calibration_controls();
                    layout_sections(h);
                    if (action == 2) {
                        if (ui.shown.calibration == CalibrationStatus::Active)
                            start(CAL_WRITE, 0);
                        else
                            ui_status::show(h, L"La calibración ya no está activa");
                        return 0;
                    }
                    return 0;
                }
            }
            if (id >= SELECT && id < SELECT + static_cast<int>(settings::count) &&
                source == ui.rows[id - SELECT].selection && IsWindowEnabled(source)) {
                const unsigned i = id - SELECT;
                if (is_switch(i) && code == BN_CLICKED) {
                    const auto v = ui.shown.state[i].value;
                    if (v)
                        start(i, 1 - *v);
                } else if (!is_switch(i)) {
                    if (code == CBN_SELENDOK ||
                        (code == CBN_SELCHANGE && !SendMessageW(source, CB_GETDROPPEDSTATE, 0, 0)))
                        start(i, selected(i));
                    else if (code == CBN_SELENDCANCEL)
                        populate(i);
                }
                return 0;
            }
            break;
        }
        case WM_DRAWITEM: {
            auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
#ifdef PREDATOR_NEXUS_SHARED
            if(d.CtlID==4081){
                gdi_engine::paint_host_toggle(d,nexus::preferences::charger_osd(nexus::preferences::predator_key));
                return TRUE;
            }
#endif
            if (d.CtlID == HARDWARE_INFO) {
                draw_hardware(d);
                return TRUE;
            }
            if (d.CtlID == timer_switch_id)
                return SendMessageW(GetParent(h), msg, w, l);
            if (d.CtlID >= SELECT && d.CtlID < SELECT + settings::count && is_switch(d.CtlID - SELECT)) {
                draw_switch(d);
                return TRUE;
            }
            break;
        }
        case WM_DESTROY:
            ui.ready = false;
            ui.closing = true;
            return 0;
        }
    } catch (const std::exception &e) {
        if (msg == WM_CREATE) {
            OutputDebugStringA("PredatorNative System creation: ");
            OutputDebugStringA(e.what());
            OutputDebugStringA("\n");
            return -1;
        }
        populate(-1);
        enable_controls();
        return 0;
    } catch (...) {
        if (msg == WM_CREATE)
            return -1;
        populate(-1);
        enable_controls();
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

void maybe_read() {
    if (ui.active && ui.available && !ui.closing && !ui.initial_started && !ui.busy()) {
        try {
            start(INITIAL_READ);
            ui.initial_started = true;
        } catch (...) {
            enable_controls();
        }
        return;
    }
    if (ui.display_pending && ui.active && ui.available && !ui.busy() && !ui.closing) {
        ui.display_pending = false;
        try {
            start(DISPLAY_READ);
        } catch (...) {
            enable_controls();
        }
        return;
    }
    if (ui.refresh.take(ui.active && ui.expanded, ui.available, ui.busy(), ui.closing)) {
        try {
            start(BATTERY_READ);
        } catch (...) {
            enable_controls();
        }
    }
}
}

HWND create(HWND parent, HFONT font, HFONT heading, HFONT help, int dpi) {
    ui.font = font;
    ui.heading = heading;
    ui.help = help;
    ui.dpi = dpi;
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"PredatorSettings.HardwarePanel";
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Cannot register hardware panel");
    ui.ready = false;
    ui.closing = false;
    ui.panel = CreateWindowExW(
        WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0,
        px(settings::layout::panel_top), px(settings::layout::width),
        px(settings::layout::panel_height(false) + extra_height()), parent, nullptr, wc.hInstance, nullptr);
    if (!ui.panel)
        throw std::runtime_error("Cannot create hardware panel");
    return ui.panel;
}

void show(bool active) {
    if (!ui.panel)
        return;
    const bool entering = active && !ui.active;
    ui.active = active;
    ui.read_initial.store(active, std::memory_order_release);
    if (!active) {
        ui.cal_confirm = 0;
        ui.refresh.cancel();
        ui.display_pending = false;
    } else if (entering) {
        if (ui.initial_started && ui.shown.initial_complete)
            ui.display_pending = true;
        if (ui.expanded)
            ui.refresh.request(true);
    }
    ShowWindow(ui.panel, active ? SW_SHOW : SW_HIDE);
    enable_controls();
    maybe_read();
}

void set_available(bool available) {
    if (!ui.panel)
        return;
    const bool changed = ui.available != available;
    ui.available = available;
    if (changed && ui.active)
        enable_controls();
    if (ui.active)
        maybe_read();
}

void refresh_battery() {
    if (!ui.panel || ui.closing || !ui.active || !ui.expanded)
        return;
    ui.refresh.request(true);
    maybe_read();
}

HWND window() noexcept {
    return ui.panel;
}

bool battery_expanded() noexcept {
    return ui.expanded;
}

int sections_extra_height() noexcept {
    return extra_height();
}

bool busy() noexcept {
    return ui.busy();
}

HANDLE worker_handle() noexcept {
    return ui.busy() ? ui.worker.native_handle() : nullptr;
}

void finish() {
    if (ui.busy())
        finish_impl();
}

void begin_close() {
    ui.closing = true;
    ui.read_initial.store(false, std::memory_order_release);
    ui.refresh.cancel();
    if (ui.panel)
        enable_controls();
}

void cancel_close() {
    ui.closing = false;
    ui.read_initial.store(ui.active, std::memory_order_release);
    if (ui.panel) {
        enable_controls();
        if (ui.active && ui.expanded)
            ui.refresh.request(true);
    }
}

void join() {
    if (ui.worker.joinable())
        ui.worker.join();
}
}
