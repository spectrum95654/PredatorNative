#include "preferences_store.hpp"

namespace preferences_store {

std::filesystem::path path() {
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (!n)
        throw std::runtime_error("LOCALAPPDATA");
    std::wstring p(n, L'\0');
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", p.data(), n);
    if (!len || len >= n)
        throw std::runtime_error("LOCALAPPDATA");
    p.resize(len);
    return std::filesystem::path(p) / L"GDIEngineApps" / L"PredatorNative" / L"settings.ini";
}

Lock::Lock() {
    h_ = CreateMutexW(nullptr, FALSE, L"Local\\PredatorNative_Settings_v3");
    if (!h_)
        throw std::runtime_error("Settings mutex");
    auto r = WaitForSingleObject(h_, 5000);
    if (r != WAIT_OBJECT_0 && r != WAIT_ABANDONED) {
        CloseHandle(h_);
        throw std::runtime_error("Settings lock");
    }
}

Lock::~Lock() {
    ReleaseMutex(h_);
    CloseHandle(h_);
}

std::string read_text(const std::filesystem::path &p) {
    std::ifstream f(p, std::ios::binary);
    if (!f)
        throw std::runtime_error("Cannot read settings");
    std::string s((std::istreambuf_iterator<char>(f)), {});
    if (f.bad())
        throw std::runtime_error("Settings read");
    return s;
}

Settings read_settings(const std::filesystem::path &p) {
    return preferences_model::decode(read_text(p));
}

void write_unlocked(const std::filesystem::path &p, const Settings &s) {
    auto content = preferences_model::encode(s);
    if (!p.parent_path().empty())
        std::filesystem::create_directories(p.parent_path());
    auto tmp = p;
    tmp += L".tmp";
    try {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << content;
        out.close();
        if (!out || !MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Settings save");
    } catch (...) {
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
        throw;
    }
}

void backup(const std::filesystem::path &p) {
    auto b = p;
    b += L".bak";
    for (unsigned i = 1; std::filesystem::exists(b); ++i) {
        b = p;
        b += L".bak." + std::to_wstring(i);
    }
    std::filesystem::copy_file(p, b);
}

Settings load_unlocked() {
    auto p = path();
    Settings s;
    if (!std::filesystem::exists(p)) {
        write_unlocked(p, s);
        return s;
    }
    auto raw = read_text(p);
    try {
        s = preferences_model::decode(raw);
    } catch (const std::exception &) {
        backup(p);
        write_unlocked(p, s);
        return s;
    }
    return s;
}

void write_changed(const Settings &before, const Settings &after) {
    if (preferences_model::encode(before) != preferences_model::encode(after))
        write_unlocked(path(), after);
}

Settings load() {
    Lock l;
    return load_unlocked();
}

void save_lighting(const rgb::Preferences &lighting) {
    Lock l;
    auto s = load_unlocked();
    if (!rgb::preferences_changed(s.lighting, lighting))
        return;
    s.lighting = lighting;
    write_unlocked(path(), s);
}

void save_hotkeys(hotkeys_model::Preferences p) {
    Lock l;
    auto s = load_unlocked();
    auto next = s;
    next.hotkeys = p;
    write_changed(s, next);
}

void save_thermal_flag(bool preferences_model::Settings::*flag, bool on) {
    Lock l;
    auto s = load_unlocked();
    auto next = s;
    next.*flag = on;
    write_changed(s, next);
}

void save_thermal(const thermal_model::Settings &thermal) {
    Lock l;
    auto s = load_unlocked();
    auto next = s;
    next.thermal = thermal;
    write_changed(s, next);
}

// Reset RGB/hotkeys only; preserve thermal slots (including archives) and never store window coordinates.
void save_all(const Settings &s) {
    Lock l;
    auto next = s;
    auto before = load_unlocked();
    next.thermal = before.thermal;
    next.thermal_at_logon = before.thermal_at_logon;
    next.thermal_sync = before.thermal_sync;
    next.cpu = before.cpu;
    next.cooling = before.cooling;
    next.cooling_close_on_blur = before.cooling_close_on_blur;
    write_changed(before, next);
}

void save_cooling(predator::cooling::Request r) {
    Lock l;
    auto s = load_unlocked();
    auto next = predator::cooling::remember(s.cooling, r);
    if (next == s.cooling)
        return;
    s.cooling = next;
    write_unlocked(path(), s);
}

void save_cooling_close_on_blur(bool value) {
    Lock l;
    auto s = load_unlocked();
    if (s.cooling_close_on_blur == value)
        return;
    s.cooling_close_on_blur = value;
    write_unlocked(path(), s);
}

void save_cpu(const cpu_presets::Settings &cpu) {
    Lock l;
    auto s = load_unlocked();
    auto next = s;
    next.cpu = cpu;
    write_changed(s, next);
}

void export_settings(const std::filesystem::path &destination) {
    Lock l;
    auto s = load_unlocked();
    write_unlocked(destination, s);
}

void import_settings(const std::filesystem::path &source) {
    Lock l;
    auto s = read_settings(source);
    auto p = path();
    if (std::filesystem::exists(p))
        backup(p);
    write_unlocked(p, s);
}
}
