#pragma once
#include <array>
#include <optional>
#include <charconv>
#include <algorithm>
#include <string>
#include <string_view>
#include <stdexcept>
#include "hotkeys/hotkeys_model.hpp"
#include "rgb_preferences.hpp"
#include "cooling/thermal/thermal_model.hpp"
#include "cpu/cpu_presets.hpp"
#include "cooling/cooling_model.hpp"
#include "modes/modes_model.hpp"

namespace preferences_model {
struct Settings {
    rgb::Preferences lighting = rgb::default_preferences();
    hotkeys_model::Preferences hotkeys;
    thermal_model::Settings thermal{};
    cpu_presets::Settings cpu{};
    predator::cooling::Preferences cooling{};
    bool cooling_close_on_blur = false;
    modes_model::Modes modes = modes_model::defaults;
};

std::string encode(const Settings &s);

Settings decode(std::string_view text);
}
