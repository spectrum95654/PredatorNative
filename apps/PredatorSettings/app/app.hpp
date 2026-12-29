#pragma once
// Estado compartido y declaraciones de la interfaz, agrupadas por módulo.
#include "../../common/ipc_names.hpp"
#include "predator_version.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(                                                                                             \
    linker,                                                                                                  \
    "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <algorithm>
#include <atomic>
#include <cwchar>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>
#include <thread>
#include <optional>
#include <memory>
#include <utility>
#include "rgb_preferences.hpp"
#include "rgb_queue.hpp"
#include "restore_plan.hpp"
#include "ui/ui_status.hpp"
#include "preferences/preferences_store.hpp"
#include "system/settings/settings_panel.hpp"
#include "cpu/cpu_energy.hpp"
#include <commdlg.h>
#include "system/settings/settings_model.hpp"
#include "ui/dark_ui.hpp"
#include "ui/windows_theme.hpp"
#include <GDIWindow.hpp>
#include <GDIDialog.hpp>
#include <GDIColorPicker.hpp>
#include "cooling/cooling_panel.hpp"
#include "cooling/thermal/thermal_panel.hpp"
#include "hotkeys/host/hotkeys_host.hpp"
#include "hotkeys/hotkeys_panel.hpp"
#include "controls/panel/controls_panel.hpp"
#include "system/credits_panel.hpp"
#include <GDIToast.hpp>
#include <GDIList.hpp>
#include <GDIWidgets.hpp>
#include "predator/core/activation.hpp"
#include "predator/lighting/lighting.hpp"
#include "predator/lighting/keyboard.hpp"
#include "predator/core/platform.hpp"
#include "predator/wmi/wmi.hpp"
using namespace predator;

namespace app {
inline constexpr int TIMER_SWITCH = settings_panel::timer_switch_id, DEVICES = 102;

inline constexpr UINT_PTR RGB_DEBOUNCE = 1, BATTERY_DEBOUNCE = 2, COOLING_TICK = 3, BRIGHTNESS_TICK = 23,
                          HEADER_NOTICE_TICK = 24, HEADER_CLOCK_TICK = 25;

inline constexpr int MODULE = 800;

inline constexpr UINT refresh_visible_message = WM_APP + 30, focus_close_message = WM_APP + 31;

// Power source and remaining-charge notifications, using documented Windows GUIDs.
inline constexpr GUID acdc_source = {
    0x5d3e9a59, 0xe9D5, 0x4b00, {0xa6, 0xbd, 0xff, 0x34, 0xff, 0x51, 0x65, 0x48}};

inline constexpr GUID battery_percent = {
    0xa7ad8041, 0xb45a, 0x4cae, {0x87, 0xa3, 0xee, 0xcb, 0xb4, 0x68, 0xa9, 0xe1}};

inline constexpr int PICK_ZONE = 310, PICK_AUX = 320, RGB_POWER = 330, RGB_PREVIEW = 331,
                    RGB_DIRECTION = 203;
inline constexpr int RGB_EFFECT = 340, RGB_QUICK = 350, RGB_SAME = 358;

inline constexpr auto &effects = rgb::effects;

inline constexpr const wchar_t *effect_names[] = {L"Directo", L"Estático", L"Respiración",
                                                  L"Neón",    L"Onda",     L"Desplazamiento",
                                                  L"Zoom",    L"Meteoro",  L"Destellos"};

struct Row {
    HWND effect{}, brightness{}, speed{}, direction{}, color{}, picker{}, brightness_value{}, speed_value{};
    int last_brightness = 0, last_speed = 1;
    LedEffect mode = LedEffect::Direct;
};

struct Ui {
    Row keyboard{};
    std::array<Row, 2> aux{};
    std::array<HWND, 4> zone_color{}, zone_picker{};
    int rgb_zone = 0;
    std::array<LedColor, 6> committed_colors{};
    HWND rgb_power{}, picker_edit{};
    controls_panel::Panel controls;
    bool controls_page = false;
    bool dark = false;
    std::optional<unsigned> ec_brightness;
    bool brightness_pending = false;

    HWND rgb_divider{}, effect_label{}, timer{}, direction_label{}, devices{}, rgb_preview{},
        brightness_label{}, speed_label{};
    std::vector<HWND> rgb_controls;
    HWND effect_button[9]{}, quick_color[8]{}, same_color{};
    std::array<HWND, 6> modules{};
    hotkeys_panel::Panel hotkeys;
    bool hardware_page = false, cooling_page = false, hotkeys_page = false, collect_rgb_controls = false;
    std::unique_ptr<thermal_panel::Panel> thermal;
    bool thermal_page = false, cpu_page = false;
    std::optional<cooling::Mode> thermal_exit;
    bool verify_thermal_auto = false;
    cpu_energy::Panel cpu_energy_panel;
    cooling_panel::Panel cooling;
    std::optional<cooling::Request> cooling_pending;
    bool cooling_initial = true;
    std::atomic<bool> cooling_sample{false};
    SensorChannel next_channel = SensorChannel::CpuTemperature;
    ULONGLONG cooling_due = 0;
    int system_scroll = 0, system_content = 0, system_viewport = 0;
    bool fitting = false;
    int page = 0;
    bool ready = false, updating = false, close_pending = false, profiles_created = false,
         activation_armed = false, modal_dialog = false, visible_refresh_pending = false,
         focus_close_pending = false;
    rgb::EditQueue edits;
    unsigned failed_rgb = 0, effect_edits = 0;
    enum class Work {
        Idle,
        RGB,
        RGBBatch,
        TimerRead,
        TimerWrite,
        BrightnessRead,
        CoolingRead,
        CoolingWrite,
        SaveRgb
    };
    Work work = Work::Idle;
    std::thread worker;

    struct WorkResult {
        rgb::Preferences saved;
        unsigned succeeded = 0, failed = 0;
        std::optional<unsigned> timer_observed, ec_observed;
        std::optional<FansState> fans;
        std::optional<SensorChannel> channel;
        std::optional<uint16_t> sensor;
        uint64_t sensor_tick = 0;
        bool fans_read = false, save_ok = false, batch_ok = false, all_saved = false;
        std::string cooling_error, rgb_error;
        std::optional<cooling::Request> cooling_accepted;
        bool cooling_save_failed = false, rgb_unsaved = false;
    } result;

    std::optional<unsigned> timer_state;
    bool timer_requested = false;
    HPOWERNOTIFY source_notify{}, percent_notify{};
    rgb::Preferences saved, draft;
    bool rgb_unsaved = false;
    HFONT font{}, heading{}, help{}, value_font{}, battery_font{};
    HICON header_icon{};
    gdi_engine::WindowHeader header;
    std::wstring header_title, header_context, header_notice;
    gdi_engine::NoticeKind header_notice_kind = gdi_engine::NoticeKind::Info;
    gdi_engine::ColorPickerPanel picker;
    int dpi = 96;

    bool busy() const noexcept;
};

inline Ui ui;

struct UiUpdate {
    bool old = ui.updating;

    UiUpdate();

    ~UiUpdate();
};

struct ModalDialog {
    ModalDialog();

    ~ModalDialog();
};

struct Handle {
    HANDLE h = nullptr;

    ~Handle();
};

// app/lighting/lights_restore.cpp
// Same global hardware mutex as the existing libraries; nested acquisition is recursive on Windows.
void apply_lights(const rgb::Preferences &p, LedAvailability policy = LedAvailability::RequireAll);
// Both logon and resume invoke this same full RGB restore path.
int restore();
// Use the same complete A4/A0 batch as the general illumination switch.
// One retry, no persistent process; reload preferences on each attempt.
int restore_after_unlock();

// app/widgets.cpp
int px(int n);
HWND control(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h,
             int id = 0, DWORD ex = 0);
void add(HWND c, const wchar_t *s);
void select(HWND c, int n);
int selected(HWND c);
void set_num(HWND h, unsigned n);
std::wstring text(HWND h);
void set_color(HWND h, LedColor c);
void visible(HWND h, bool yes);
int slider_pos(HWND h);
void slider_set(HWND h, unsigned n);
void slider_range(HWND h, unsigned lo, unsigned hi);

// app/lighting_page.cpp
Row &current_row();
LedTarget target_for_page(int page);
Row &row_for_page(int page);
LedTarget row_target(const Row &r);
void row_values(Row &r);
void sync_row(Row &r);
void sync_keyboard();
void sync_rgb_actions();
void page_display();
void populate_mode(int page, const rgb::Mode &m);
void populate(const rgb::Preferences &p);
rgb::Mode collect_ui(int page);
void switch_mode(int page);
void rgb_title(HWND h);
bool rgb_visible() noexcept;

// app/lighting_apply.cpp
void arm_rgb(HWND h);
void queue_rgb(HWND h, int page, bool brightness_only = false);
// UI thread snapshots all requested device settings. A one-shot worker owns COM,
// HID; the UI never waits on the hardware mutex during edits.
void flush_rgb(HWND h, bool force = false);
bool rgb_action_ready(HWND h);
void start_rgb_batch(HWND h, rgb::Preferences next, std::optional<hotkeys_model::Preferences> hotkeys = {});
void toggle_rgb_power(HWND h);

// app/lighting_color.cpp
int color_index(HWND edit);
int color_page(int index);
void commit_color(HWND h, HWND edit, bool finish);
int slider_page(HWND slider);
// Numeric fields commit on Enter or focus loss, never while digits are incomplete.
// Programmatic slider updates do not queue writes through EN_CHANGE.
int numeric_page(HWND edit);
void commit_number(HWND h, HWND edit);
// Local color preview; only an accepted value enters the existing RGB queue.

void invalidate_swatch(HWND edit);
void close_picker(HWND h, bool accept = false, bool resize = true);
void choose_color(HWND parent, HWND edit);
void make_row(HWND h, Row &r, int id, bool keyboard);
void make_rgb_extras(HWND h);
void style_effect_button(int index, bool selected);
void draw_quick_color(const DRAWITEMSTRUCT &d, int index);
void apply_quick_color(HWND h, int index);
void same_color_everywhere(HWND h);
void pick_preview_zone();
void draw_rgb_preview(const DRAWITEMSTRUCT &d);
void draw_direction(const DRAWITEMSTRUCT &d);
void draw_color(const DRAWITEMSTRUCT &d, HWND edit);

// app/keyboard_timer.cpp
void timer_display();
void start_brightness(HWND h);
void sync_settings();
void start_timer(HWND h, std::optional<unsigned> requested);
void draw_timer(const DRAWITEMSTRUCT &d);

// app/cooling_actions.cpp
bool cooling_visible(HWND h);
void stop_cooling(HWND h);
void arm_cooling(HWND h, UINT delay = 0);
void cooling_enable(bool blocked);
void start_cooling(HWND h, std::optional<cooling::Request> request, bool full);
void pump_cooling(HWND h);
void queue_cooling(HWND h, std::optional<cooling::Request> r);
void ensure_thermal(HWND h);
void show_thermal_mode(HWND h, bool on);
void exit_thermal_mode(HWND h, cooling::Mode m, bool verify);
void select_cooling_mode(HWND h);

// app/preferences_transfer.cpp
void transfer_preferences(HWND h, bool importing);
void general_preferences(HWND h);

// app/navigation.cpp
void draw_module(const DRAWITEMSTRUCT &d);
void show_page(HWND h, int module, int page, bool initial = false);
// Aplica el tema a la aplicación; la preferencia es la de Windows.
void apply_theme(HWND h, bool dark);

// app/window_layout.cpp
// System is a child panel: keep the common header fixed and scroll only it.
void scroll_system(HWND h, int pos);
void fit_window(HWND h);
bool close_on_focus_loss();
void queue_visible_refresh(HWND h);
void queue_focus_close(HWND h);
void refresh_header_clock(HWND h);
bool battery_visible() noexcept;
void stop_battery_events(HWND h);
void sync_battery_events(HWND h);

// app/window.cpp
void make_ui(HWND h);
int gui(HINSTANCE inst);

// app/window_proc.cpp
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l);

// app/shutdown.cpp
// Normal close drains pending edits and retries a failed persistence operation.
void finish_close(HWND h);
void finish_work(HWND h);
} // namespace app
