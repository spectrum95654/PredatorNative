#pragma once
#include "ui_messages.hpp"
#include <windows.h>
#include "settings_model.hpp"

namespace settings_panel {
inline constexpr UINT work_started_message = WM_APP + 1;
inline constexpr int timer_switch_id = predator::settings::control_ids::timer_switch;
inline constexpr int prefs_first_id = predator::settings::control_ids::prefs_reset,
                     prefs_export_id = predator::settings::control_ids::prefs_export,
                     prefs_import_id = predator::settings::control_ids::prefs_import;
inline constexpr UINT layout_changed_message = ui_messages::layout_changed;
HWND window() noexcept;
bool battery_expanded() noexcept;
int sections_extra_height() noexcept;
HWND create(HWND parent, HFONT font, HFONT heading, HFONT help, int dpi);
void show(bool active);
void set_available(bool available);
void refresh_battery();
bool busy() noexcept;
HANDLE worker_handle() noexcept;
void finish();
void begin_close();
void cancel_close();
void join();
}
