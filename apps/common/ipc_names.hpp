#pragma once
namespace predator_ipc {
inline constexpr wchar_t gui_gate[]=L"Local\\PredatorSettings_GUI_PHN16_73";
inline constexpr wchar_t hotkeys_gate[]=L"Local\\PredatorSettings.Hotkeys.PHN16-73";
inline constexpr wchar_t hotkeys_stop[]=L"Local\\PredatorSettings.Hotkeys.Stop.PHN16-73";
inline constexpr wchar_t restore_gate[]=L"Local\\PredatorNative.Restore";
inline constexpr wchar_t thermal_gate[]=L"Local\\PredatorNative.Thermal.Active";
inline constexpr wchar_t thermal_stop[]=L"Local\\PredatorNative.Thermal.Stop";
inline constexpr unsigned thermal_state_message=0x8000+125;
inline constexpr wchar_t gui_window[]=L"PredatorSettings.Native";
inline constexpr wchar_t hotkeys_window[]=L"PredatorSettings.Hotkeys.Native";
}
