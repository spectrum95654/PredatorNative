#pragma once
namespace predator_ipc {
inline constexpr wchar_t gui_gate[]=L"Local\\PredatorSettings_GUI_PHN16_73";
inline constexpr wchar_t hotkeys_gate[]=L"Local\\PredatorSettings.Hotkeys.PHN16-73";
inline constexpr wchar_t hotkeys_stop[]=L"Local\\PredatorSettings.Hotkeys.Stop.PHN16-73";
inline constexpr wchar_t restore_gate[]=L"Local\\PredatorNative.Restore";
inline constexpr wchar_t thermal_gate[]=L"Local\\PredatorNative.Thermal.Active";
inline constexpr wchar_t thermal_stop[]=L"Local\\PredatorNative.Thermal.Stop";
inline constexpr wchar_t thermal_clean[]=L"Local\\PredatorNative.Thermal.Clean";
inline constexpr unsigned page_get_message=0x8000+208, page_set_message=0x8000+209;
inline constexpr unsigned touchpad_get_message=0x8000+210,touchpad_state_message=0x8000+211,mic_state_message=0x8000+212; // 0 unknown, 1 blocked, 2 enabled
inline constexpr unsigned touchpad_set_message=0x8000+213,touchpad_result_message=0x8000+214; // desired/state: 1 off, 2 on; result 1 success, 0 failure, 2 physical conflict
inline constexpr unsigned thermal_watch_message=0x8000+126;
inline constexpr unsigned thermal_alert_message=0x8000+127;
inline constexpr unsigned thermal_state_message=0x8000+125;
inline constexpr wchar_t gui_window[]=L"PredatorSettings.Native";
inline constexpr wchar_t hotkeys_window[]=L"PredatorSettings.Hotkeys.Native";
}
