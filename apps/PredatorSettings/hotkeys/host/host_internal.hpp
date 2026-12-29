#pragma once
// Declaraciones internas compartidas por los módulos de hotkeys_host.
#include "../turbo_oc/turbo_oc.hpp"
#include "../../../common/ipc_names.hpp"
#include "preferences/preferences_store.hpp"
#include "cooling/thermal/thermal_runtime.hpp"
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
#include "hotkeys/battery_osd.hpp"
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
namespace detail {
inline constexpr auto &gate_name = predator_ipc::hotkeys_gate;
inline constexpr auto &stop_name = predator_ipc::hotkeys_stop;
inline constexpr auto &receiver_class = predator_ipc::hotkeys_window;

inline constexpr UINT tray_message = WM_APP + 205, reload_message = WM_APP + 206,
               show_profile_message = WM_APP + 207;
inline constexpr UINT tray_id = 1;
inline constexpr UINT_PTR resume_rgb_timer = 8, auto_profile_timer = 9, battery_osd_timer = 10,
                   deferred_osd_timer = 11, touch_refresh_timer = 12;
// The EC needs a moment to identify the charger after it is plugged in.
inline constexpr UINT auto_delay_ms = 750, charger_settle_ms = 1200, unplug_osd_ms = 250;
// Match the logon task's 10-second hardware settling time.
inline constexpr UINT resume_rgb_delay_ms = 10000, unlock_rgb_delay_ms = 3000;
inline constexpr GUID acdc_source = {0x5d3e9a59, 0xe9D5, 0x4b00, {0xa6, 0xbd, 0xff, 0x34, 0xff, 0x51, 0x65, 0x48}};
inline constexpr GUID battery_percent = {
    0xa7ad8041, 0xb45a, 0x4cae, {0x87, 0xa3, 0xee, 0xcb, 0xb4, 0x68, 0xa9, 0xe1}};

void gui_notify(UINT message, WPARAM w = 0, LPARAM l = 0) noexcept;

HICON tray_icon();

struct Handle {
    HANDLE h = nullptr;

    ~Handle();
};

std::filesystem::path executable();

bool launch(const wchar_t *args);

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
    int last_on_ac = -1; // Used by `direct` only; -1 until the first check, then the last source.
    bool battery_pending = false;
    ULONGLONG auto_due = 0, battery_osd_until = 0, touch_recover_until = 0;
    std::optional<predator::OsdState> deferred_osd;
    thermal_runtime::Handle thermal_process, thermal_gate, thermal_clean, thermal_stop_event;
    bool thermal_warned = false;
    std::optional<predator::Profile> auto_profile; // escrito por `direct`, leído tras join
    turbo_oc::Resident overclock;

    void overclock_profile(predator::Profile p) {
        overclock.profile(p == predator::Profile::Turbo);
    }

    std::optional<bool> physical_touch() const noexcept;

    std::optional<bool> effective_touch() const noexcept;

    static unsigned touch_code(std::optional<bool> state) noexcept;

    bool watch_thermal(DWORD pid, HWND worker);

    void thermal_alert(WPARAM status);

    void release_thermal();

    void thermal_finished();

    ~Host();

    NOTIFYICONDATAW tray_data();

    void remove_icon();

    void sync_icon();

    // Later events coalesce and never shorten a pending settling wait.
    void schedule_auto(UINT delay = auto_delay_ms);

    void automatic();

    void reload();

    void activate();

    void cancel_resume_rgb() noexcept;

    void arm_resume_rgb(UINT delay = resume_rgb_delay_ms) noexcept;

    // Resume without a locked session uses the existing settling delay. When locked,
    // the unlock event is authoritative; cancel stale timers and coalesce events.
    // Windows reports the current value on registration: only real changes show the OSD.
    // Unplug needs no EC; on plug the automatic profile's single query also feeds the OSD.
    void power_condition_changed(DWORD value);

    void show_unplugged();

    void charger_known();

    // Fn+F10 reports "enabled" but Windows still has the touchpad off (turned off from
    // the app, mouse removed): turn Windows back on. Event driven, no polling.
    void recover_touchpad();

    void show_battery(battery_osd::Source source);

    // The automatic profile change follows the charger: queue it behind the battery OSD.
    void show_after_battery(predator::OsdState state);

    void show_deferred();

    void cancel_battery_osd() noexcept;

    void power_event(WPARAM w, LPARAM l);

    void session_changed(predator::SessionChange s);

    void restore_after_resume();

    void change_profile(predator::Profile p);

    void request_menu();

    void finish_direct();

    // Punto de anclaje: el icono de la bandeja, fuera de la barra de tareas.
    POINT tray_anchor(POINT cursor) const;

    void menu(const std::optional<predator::ProfileStatus> &status, POINT pt);

    void hide() noexcept;

    bool apply_system_theme() noexcept;

    void show(predator::OsdState state);
};

LRESULT CALLBACK receiver(HWND h, UINT m, WPARAM w, LPARAM l);

void register_class(HINSTANCE instance, const wchar_t *name, WNDPROC proc);
}
}
