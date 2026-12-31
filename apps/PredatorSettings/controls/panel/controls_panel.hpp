#pragma once
#include "ui/dark_ui.hpp"
#include "preferences/preferences_store.hpp"
#include "system/settings/settings_panel.hpp"
#include "system/settings/settings_model.hpp"
#include "ui/ui_status.hpp"
#include "controls/connectivity/audio/audio.hpp"
#include "controls/windows/toggles/windows_toggles.hpp"
#include "controls/devices/devices_panel.hpp"
#include "controls/performance/performance_popup.hpp"
#include "audio/advanced/advanced_audio.hpp"
#include "controls/connectivity/radio/radio.hpp"
#include "controls/windows/system_actions/system_actions.hpp"
#include "controls/performance/collector/gpu/gpu_telemetry.hpp"
#include "controls/performance/collector/gpu/gpu_model.hpp"
#include "brightness_model.hpp"
#include <cstring>
#include <cwchar>
#include <GDIPopup.hpp>
#include <GDIList.hpp>
#include <memory>
#include "predator/power/profiles.hpp"
#include "predator/power/sensors.hpp"
#include "predator/power/battery.hpp"
#include "predator/input/touchpad.hpp"
#include "../../../common/ipc_names.hpp"
#include "predator/wmi/wmi.hpp"
#include <shellapi.h>
#include <thread>
#include <atomic>
#include <vector>
#include <set>
#include <powrprof.h>
#include <reason.h>
#include <GDILoading.hpp>
#include "modes/modes_model.hpp"

namespace controls_panel {
inline constexpr UINT audio_message = WM_APP + 110, radio_message = WM_APP + 111,
                      sample_message = WM_APP + 112, display_done = WM_APP + 114,
                      brightness_done = WM_APP + 115, initialize_message = WM_APP + 116,
                      brightness_event_message = WM_APP + 118, night_event_message = WM_APP + 119,
                      energy_event_message = WM_APP + 120, mode_done = WM_APP + 121;
// Enviado a la ventana principal; wParam != 0 apaga la iluminación.
inline constexpr UINT mode_lights_message = WM_APP + 190;
inline constexpr UINT_PTR energy_verify_timer = 2, touch_verify_timer = 3;
inline constexpr GUID brightness_event_guid = {
    0x8ffee2c6, 0x2d01, 0x46be, {0xad, 0xb9, 0x39, 0x8a, 0xdd, 0xc5, 0xb4, 0xff}};
inline constexpr int wifi_id = 1101, bt_id = 1102, touch_id = 1103, mic_id = 1104, brightness_id = 1105,
                     power_id = 1106, project_id = 1107, hz_id = 1108, volume_id = 1109, mute_id = 1110,
                     output_id = 1111, input_id = 1112, performance_id = 1113, drr_id = 1114,
                     devices_id = 1115, audio_advanced_id = 1116, taskbar_id = 1117, night_id = 1118,
                     energy_id = 1119, module_id = 1130, mode_id = 1140, mode_gear_id = 1143;

// Sin valor = no se pudo leer; su icono no se dibuja.
struct ModuleState {
    std::optional<predator::Profile> profile;
    std::optional<predator::cooling::Mode> cooling;
    std::optional<bool> lights_off;
    std::optional<predator::LedEffect> effect;
    std::optional<unsigned> energy;
    bool thermal = false;
};

ModuleState read_module_state() noexcept;

// Event subscription is scoped to the visible Controls panel, like audio/radio.
// The handler never touches HWND controls from a WMI callback thread.
struct BrightnessEvents {
    predator::wmi::Subscription subscription;

    BrightnessEvents(HWND h, WPARAM serial, const std::wstring &instance)
        : subscription(predator::wmi::subscribe(
              predator::wmi::Namespace::Wmi, L"SELECT * FROM WmiMonitorBrightnessEvent",
              [h, serial, instance](const predator::wmi::Object &event) {
                  if (event.text(L"InstanceName") != instance)
                      return;
                  const auto value = event.number(L"Brightness");
                  if (value <= 100)
                      PostMessageW(h, brightness_event_message, serial, static_cast<LPARAM>(value));
              })) {}
};

// Discover the active panel and its supported levels once, not on each slider write.
struct BrightnessTarget {
    std::wstring instance, path;
    std::vector<unsigned> levels;
    int current = -1;
};

BrightnessTarget discover_brightness();

int write_brightness(const BrightnessTarget &target, unsigned requested);

std::wstring percent(int n);

std::wstring temp(std::optional<uint16_t> n);

struct Panel {
    HWND panel{}, parent{};
    HFONT font{}, values{};
    int dpi = 96;
    bool shown = false, updating = false, touch_pending = false, display_busy = false,
         reopening_frequency = false, touch_target = false;
    WPARAM generation = 0;
    std::atomic<bool> sample_active{false};
    predator::wmi::Task worker;
    Audio::Session audio;
    Radios::Session radios;
    unsigned battery_level = 101; // >100 means unknown
    bool battery_charging = false;
    dark_ui::PG source_icon = dark_ui::PG::ActionBattery;
    HWND battery{}, battery_flow{}, battery_detail{}, battery_rate{}, battery_time{}, bar{}, wifi{}, bt{},
        touchpad{}, mic{}, taskbar{}, night{}, energy{}, bright{}, bright_value{}, power{}, projection{},
        frequency{}, frequency_loading{}, volume{}, volume_value{}, audio_format{}, mute{}, output{}, input{},
        performance{}, devices{}, audio_advanced{};
    std::vector<unsigned> rates;
    std::wstring display_name;
    std::optional<bool> touch_enabled;
    SystemActions::DynamicRefresh dynamic_refresh{};

    struct DisplayResult {
        std::vector<unsigned> rates;
        std::wstring name;
        SystemActions::DynamicRefresh drr{};
        unsigned current = 0;
        bool failed = false;
    };

    DisplayResult display_result;
    std::thread display_worker;
    predator::wmi::Task brightness_task;
    bool reopen_after_read = false, display_dirty = false, brightness_read_pending = false;
    int brightness_result = -1;
    bool brightness_write = false;
    HPOWERNOTIFY brightness_notify{};
    std::unique_ptr<BrightnessEvents> brightness_events;
    bool brightness_event_attempted = false;
    BrightnessTarget brightness_target, brightness_discovery;
    BrightnessModel brightness_model;
    bool brightness_ready = false;
    ULONGLONG next_brightness_write = 0;
    windows_toggles::RegistryWatch night_watch, energy_watch;
    HPOWERNOTIFY energy_notify{};
    windows_toggles::PublishEnergy energy_publish{};
    int energy_state = -1, energy_pending = -1;
    ULONGLONG energy_verify_due = 0;
    ULONGLONG battery_tick = 0;

    struct Sample {
        SYSTEM_POWER_STATUS sys{};
        bool valid = false;
        std::optional<predator::PowerSource> source;
        predator::BatteryTelemetry battery;
        ModuleState modules;
    } sample;

    HWND module_strip{};
    ModuleState modules;
    bool resample = false;

    HWND mode_button[modes_model::count]{}, mode_gear{}, mode_label{};
    modes_model::Modes modes_config = modes_model::defaults;
    std::thread mode_worker;
    unsigned mode_failed = 0;
    int mode_running = -1, mode_last = -1;

    void create_modes();
    void load_modes() noexcept;
    void show_active_mode();
    void apply_mode(unsigned index);
    void finish_mode();
    void edit_modes();
    static bool change_rate(const std::wstring &name, bool drr, unsigned hz);

    void create_modules();

    void show_modules();

    void draw_module_state(const DRAWITEMSTRUCT &item);

    int px(int v) const;

    static constexpr int gap = predator::settings::layout::vertical_gap;
    static constexpr int modes_y = 100 + gap;
    static constexpr int card_top = modes_y + 30 + gap, slider_y = card_top + 10 + 32 + gap + 3,
                         combo_y = slider_y + 29 + gap, combo2_y = combo_y + 30 + gap,
                         card_bottom = combo2_y + 30 + gap, perf_top = card_bottom + gap, perf_y = perf_top;

    int height() const;

    HWND add(gdi_engine::NativeHostKind kind, const wchar_t *t, DWORD style, int x, int y, int width, int ht,
             int id = 0);

    HWND label(const wchar_t *t, int x, int y, int w, int h = 20, DWORD style = 0);

    HWND combo(int id, int x, int y, int w);

    HWND button(const wchar_t *t, int id, int x, int y, int w,
                gdi_engine::Glyph glyph = gdi_engine::Glyph::Count,
                gdi_engine::ActionIconPainter painter = nullptr, int h = 30, bool icon_only = false);

    void state_button(HWND h, gdi_engine::Glyph glyph, int state,
                      gdi_engine::ActionIconPainter painter = nullptr, bool icon_only = true);

    HWND progress(int id, int x, int y, int w, int h, bool green = false);

    static void set(HWND h, const std::wstring &s);

    static void append(HWND h, const wchar_t *s);

    static int selected(HWND h);

    static void select(HWND h, int n);

    static void slider(HWND h, int n);

    void create(HWND p, HFONT f, HFONT v, int d, int top);

    void layout();

    void refresh_audio(bool refresh_devices);

    void refresh_night();

    void present_energy(int state);

    void refresh_energy(bool final_check = false);

    void toggle_energy();

    void start_windows_toggles();

    void stop_windows_toggles();

    void refresh_radios();

    static DisplayResult read_display();

    void display_loading(bool on);

    void refresh_display(bool reopen = true, std::optional<unsigned> change = {});

    void finish_display(WPARAM serial);

    void request_brightness(bool read = false);

    void show_brightness(int value);

    void brightness_event(unsigned value);

    void finish_brightness(WPARAM serial);

    void request(bool force_battery = false);

    void apply_sample();

    void touch_state(unsigned state);

    // 0 desconocido, 1 bloqueado, 2 activo (incluye el bloqueo físico que conoce el residente).
    static unsigned host_touch_code();

    // Única lectura de mouse/touchpad: al hacer clic. Sin sondeo ni notificaciones.
    void toggle_touchpad();

    void verify_touchpad();

    void initialize();

    void show(bool b);

    // Joins this panel's jobs and applies the last slider value. Idempotent; must
    // run before wmi::shutdown().
    void flush_tasks() noexcept;

    ~Panel();

    static void power_icon(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept;

    // Use Explorer's native auto-hide setting, not window hiding or registry edits.
    static APPBARDATA taskbar_data() noexcept;

    static int taskbar_state(APPBARDATA &data) noexcept;

    void present_taskbar(int state);

    void refresh_taskbar();

    void toggle_taskbar();

    static bool taskbar_small() noexcept;

    void toggle_taskbar_size();

    void power_menu();

    void command(int id, int code);

    void scroll(HWND h, int code);

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
};
}
