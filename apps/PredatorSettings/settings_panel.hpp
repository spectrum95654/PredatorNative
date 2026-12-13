#pragma once
#include <windows.h>
namespace settings_panel {
inline constexpr UINT work_started_message=WM_APP+1;
inline constexpr int timer_switch_id=400;
inline constexpr int prefs_first_id=170,prefs_export_id=172,prefs_import_id=173;
inline constexpr UINT layout_changed_message=WM_APP+2;
HWND window() noexcept;
bool battery_expanded() noexcept;
int sections_extra_height() noexcept;
unsigned cooling_interval_ms() noexcept;
HWND create(HWND parent,HFONT font,HFONT heading,HFONT help,int dpi);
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
