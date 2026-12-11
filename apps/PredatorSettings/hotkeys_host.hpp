#pragma once
#include <windows.h>
#include <filesystem>
#include "hotkeys_model.hpp"
namespace hotkeys_host {
inline constexpr UINT state_message=WM_APP+211, profile_message=WM_APP+212, profile_error_message=WM_APP+213;
int run(HINSTANCE instance);
bool start() noexcept;
bool stop() noexcept;
bool running() noexcept;
void open_settings() noexcept;
hotkeys_model::Preferences load();
void save(hotkeys_model::Preferences p);
void reload_preferences() noexcept;
void notify_profile(predator::Profile p) noexcept;
bool startup_enabled();
void startup_enabled(bool enabled);
}
