#pragma once

namespace predator_ipc {
inline constexpr wchar_t gui_gate[] = L"Local\\PredatorSettings_GUI_PHN16_73";
inline constexpr wchar_t hotkeys_gate[] = L"Local\\PredatorSettings.Hotkeys.PHN16-73";
inline constexpr wchar_t hotkeys_stop[] = L"Local\\PredatorSettings.Hotkeys.Stop.PHN16-73";
inline constexpr wchar_t restore_gate[] = L"Local\\PredatorNative.Restore";
inline constexpr wchar_t thermal_gate[] = L"Local\\PredatorNative.Thermal.Active";
inline constexpr wchar_t thermal_stop[] = L"Local\\PredatorNative.Thermal.Stop";
inline constexpr wchar_t thermal_clean[] = L"Local\\PredatorNative.Thermal.Clean";
inline constexpr unsigned page_get_message = 0x8000 + 208, page_set_message = 0x8000 + 209;
// Reserve the existing notification IDs; all cross-process IDs live here.
inline constexpr unsigned touchpad_get_message = 0x8000 + 210;
inline constexpr unsigned hotkeys_state_message = 0x8000 + 211, hotkeys_profile_message = 0x8000 + 212,
                          hotkeys_profile_error_message = 0x8000 + 213;
inline constexpr unsigned overclock_error_message = 0x8000 + 214; // wParam: turbo_oc::Result
// New control IDs must not overlap the existing Hotkeys notifications.
inline constexpr unsigned touchpad_state_message = 0x8000 + 215,
                          mic_state_message = 0x8000 + 216; // touchpad: 0 unknown, 1 blocked, 2 enabled
inline constexpr unsigned
    touchpad_set_message = 0x8000 + 217,
    touchpad_result_message =
        0x8000 + 218; // desired/state: 1 off, 2 on; result 1 success, 0 failure, 2 physical conflict
// GUI -> resident: show the touchpad OSD (wParam 1 enabled, 0 disabled).
inline constexpr unsigned touchpad_osd_message = 0x8000 + 219;
inline constexpr unsigned thermal_watch_message = 0x8000 + 126;
inline constexpr unsigned thermal_alert_message = 0x8000 + 127;
inline constexpr unsigned thermal_state_message = 0x8000 + 125;

constexpr bool unique_messages() noexcept {
    constexpr unsigned ids[] = {
        page_get_message,        page_set_message,        touchpad_get_message,
        hotkeys_state_message,   hotkeys_profile_message, hotkeys_profile_error_message,
        touchpad_state_message,  mic_state_message,       touchpad_set_message,
        touchpad_result_message, thermal_watch_message,   thermal_alert_message,
        thermal_state_message,   touchpad_osd_message,    overclock_error_message};
    for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
        for (unsigned j = i + 1; j < sizeof(ids) / sizeof(ids[0]); ++j)
            if (ids[i] == ids[j])
                return false;
    return true;
}

static_assert(unique_messages(), "PredatorNative IPC message IDs must be unique");
inline constexpr wchar_t gui_window[] = L"PredatorSettings.Native";
inline constexpr wchar_t hotkeys_window[] = L"PredatorSettings.Hotkeys.Native";
}
