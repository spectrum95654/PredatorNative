#pragma once
// Declaraciones internas compartidas por los módulos de settings_panel.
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
#include "system/system_info.hpp"
#include "system/hardware_card.hpp"
#include "settings_panel.hpp"
#include "ui/dark_ui.hpp"
#include "ui/ui_status.hpp"
#include "predator/devices/mux.hpp"
#include "predator/power/battery.hpp"
#include "predator/devices/usb.hpp"
#include "predator/devices/display.hpp"
#include "predator/core/platform.hpp"
#include "predator/power/profiles.hpp"
#include <GDIAction.hpp>
#include <GDIPopup.hpp>
#include "system/calibration/calibration_dialog.hpp"
#include "system/update/windows_update_popup.hpp"
#include "predator/wmi/wmi.hpp"
using namespace predator;
using settings::Field;

namespace settings_panel {
namespace detail {
using namespace predator::settings::control_ids;
inline constexpr int SELECT = select_base, BATTERY_EXPAND = battery_expand, CAL_START = cal_start,
              CAL_CANCEL = cal_cancel, CAL_YES = cal_yes, CAL_NO = cal_no, PREFS_EXPAND = prefs_expand,
              HARDWARE_INFO = hardware_info;
inline constexpr int INITIAL_READ = -1, BATTERY_READ = -2, CAL_WRITE = -5, DISPLAY_READ = -6;
inline constexpr std::array<const wchar_t *, settings::layout::telemetry_count> battery_names{
    L"Nivel de carga", L"Salud de la batería", L"Desgaste",         L"Ciclos de carga",
    L"Temperatura",    L"Capacidad de diseño", L"Capacidad máxima", L"Energía restante",
    L"Tensión",        L"Corriente",           L"Potencia",         L"Alimentación",
    L"Fabricante",     L"Calibración"};
inline constexpr std::array<const wchar_t *, settings::count> names{
    L"Modo gráfico (MUX)",    L"Límite de carga al 80 %",      L"Carga USB (equipo apagado)",
    L"Overdrive de pantalla", L"Animación de arranque (POST)", L"Bloquear tecla Windows"};
inline constexpr const wchar_t *mux_choices[] = {L"Optimus", L"Solo NVIDIA", L"Automático"};
inline constexpr const wchar_t *battery_choices[] = {L"100 %", L"80 %"};
inline constexpr const wchar_t *usb_choices[] = {L"Desactivado", L"10 %", L"20 %", L"30 %"};
inline constexpr const wchar_t *display_choices[] = {L"Desactivado", L"Activado"};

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
    HWND windows_update_button{};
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
    bool prefs_open = false;
    HWND hardware_card{};
    system_info::Info hardware;
    int battery_children_offset = 0;
    HWND prefs_header{};
    std::array<HWND, 3> prefs_buttons{};
    int cal_confirm = 0;
    HWND cal_note{}, cal_yes{}, cal_no{};

    bool busy() const noexcept;
};

inline Ui ui;

int px(int n);

const wchar_t *choice_name(unsigned i, int v);

State read_one(Field f);

void write_one(Field f, int v);

std::wstring format_value(double value, const wchar_t *format);

const wchar_t *calibration_text(CalibrationStatus s);

void read_telemetry(Result &r);

void display_unknown(Result &r);

void decode_display(Result &r, uint64_t raw);

void read_display(Result &r);

void run_work(int index, int requested, Result previous);

HWND control(HWND h, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int height,
             int id = 0, DWORD ex = 0);

int selected(unsigned i);

bool is_switch(unsigned i);

void maybe_read();

void calibration_controls();

void enable_controls();

void populate(int index);

void draw_switch(const DRAWITEMSTRUCT &d);

void start(int index, int requested = 0);

void finish_impl();

inline constexpr int hardware_height = hardware_card::height; // always visible

int hardware_extra();

int extra_height();

void draw_hardware(const DRAWITEMSTRUCT &d);

void update_section_icons();

void layout_sections(HWND h);

void make_battery(HWND h);

void toggle_battery(HWND h);

void make_battery(HWND h);

void make_ui(HWND h);

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l);

void maybe_read();
}
}
