#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include "predator/config_protocol.hpp"
#include "predator/lighting_protocol.hpp"
#include <vector>
#include <array>
namespace predator {
// UI preferences only. Never persists or reapplies hardware writes.
struct Preferences {bool osd_enabled=true,osd_locks=true,osd_mic=true,osd_touchpad=true,osd_profiles=true;};
std::string encode_preferences(const Preferences&);
Preferences decode_preferences(std::string_view);
Preferences load_preferences(const std::filesystem::path&);
// Explicit caller-selected file; atomic replacement on Windows. No autostart.
void save_preferences(const std::filesystem::path&,const Preferences&);
// Explicitly saved user choices, not a hardware snapshot or automatic restore plan.
// No hardware I/O occurs in this module. Absent fields mean no preference.
enum class FanPreferenceMode { Auto, MaxBoth, MaxCpu, MaxGpu, ManualCpu, ManualGpu, ManualBoth };
struct FanPreference {FanPreferenceMode mode;unsigned cpu_percent=50,gpu_percent=50;};
struct HardwarePreferences {
 std::optional<Profile> profile;
 std::optional<FanPreference> fans;
 std::vector<LedSettings> lights; // up to six non-overlapping zones, or group masks
 std::optional<unsigned> keyboard_timeout;
 std::optional<bool> battery_limit,overdrive;
 std::optional<UsbCharge> usb;
 std::optional<MuxMode> mux;
 // Last editable brightness for OperatingMode only (wire brightness is zero).
 std::array<std::optional<unsigned>,3> rgb_brightness{};
};
std::string encode_hardware_preferences(const HardwarePreferences&);
HardwarePreferences decode_hardware_preferences(std::string_view);
HardwarePreferences load_hardware_preferences(const std::filesystem::path&);
void save_hardware_preferences(const std::filesystem::path&,const HardwarePreferences&);
}
