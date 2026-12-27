#pragma once
#include <windows.h>
#include <filesystem>
#include "hotkeys/hotkeys_model.hpp"
#include "../../../common/ipc_names.hpp"

namespace hotkeys_host {
inline constexpr UINT state_message = predator_ipc::hotkeys_state_message,
                      profile_message = predator_ipc::hotkeys_profile_message,
                      profile_error_message = predator_ipc::hotkeys_profile_error_message;
int run(HINSTANCE instance);
bool running() noexcept;
void open_settings() noexcept;
hotkeys_model::Preferences load();
void save(hotkeys_model::Preferences p);
void reload_preferences() noexcept;
void notify_profile(predator::Profile p) noexcept;
bool startup_enabled();
void startup_enabled(bool enabled);
}
