#pragma once
#include "preferences_model.hpp"
#include <windows.h>
#include <fstream>
#include <iterator>
#include <filesystem>

namespace preferences_store {
using preferences_model::Settings;

std::filesystem::path path();

// Short-lived interprocess lock. No polling, worker or permanently open handle.
class Lock {
    HANDLE h_{};

public:
    Lock();

    ~Lock();

    Lock(const Lock &) = delete;
    Lock &operator=(const Lock &) = delete;
};

std::string read_text(const std::filesystem::path &p);

Settings read_settings(const std::filesystem::path &p);

void write_unlocked(const std::filesystem::path &p, const Settings &s);

void backup(const std::filesystem::path &p);

Settings load_unlocked();

void write_changed(const Settings &before, const Settings &after);

Settings load();

void save_lighting(const rgb::Preferences &lighting);

void save_hotkeys(hotkeys_model::Preferences p);

void save_thermal(const thermal_model::Settings &thermal);

// ThermalAtLogon y ThermalSync, en [General].
void save_thermal_flag(bool preferences_model::Settings::*flag, bool on);

// Reset RGB/hotkeys only; preserve thermal slots (including archives) and never store window coordinates.
void save_all(const Settings &s);

void save_cooling(predator::cooling::Request r);

void save_cooling_close_on_blur(bool value);

void save_cpu(const cpu_presets::Settings &cpu);

void export_settings(const std::filesystem::path &destination);

void import_settings(const std::filesystem::path &source);
}
