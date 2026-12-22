#include "predator/display.hpp"
#include "predator/config_protocol.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include <stdexcept>

namespace predator {
namespace {
bool read_post(Wmi &w) {
    return decode_post_animation(w.acer_call(L"AcerGamingFunction", L"GetGamingMiscSetting", 0x06));
}

bool read(Wmi &w) {
    return decode_overdrive(w.acer_call(L"AcerGamingFunction", L"GetGamingProfile", 0));
}
}

unsigned long long read_display_profile_raw() {
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    return w.acer_call(L"AcerGamingFunction", L"GetGamingProfile", 0);
}

bool read_windows_lock() {
    return decode_windows_lock(read_display_profile_raw());
}

unsigned long long set_windows_lock(bool blocked) {
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    auto read = [&] { return w.acer_call(L"AcerGamingFunction", L"GetGamingProfile", 0); };
    w.acer_call(L"AcerGamingFunction", L"SetGamingProfile", windows_lock_command(blocked), true);
    auto raw = read();
    if (decode_windows_lock(raw) != blocked)
        throw std::runtime_error("Windows key lock readback mismatch");
    return raw;
}

bool read_overdrive() {
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    return read(w);
}

void set_overdrive(bool b) {
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    w.acer_call(L"AcerGamingFunction", L"SetGamingProfile", overdrive_command(b), true);
    Sleep(100);
    if (read(w) != b)
        throw std::runtime_error("Overdrive readback mismatch");
}

bool read_post_animation() {
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    return read_post(w);
}

void set_post_animation(bool enabled) {
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    w.acer_call(L"AcerGamingFunction", L"SetGamingMiscSetting", post_animation_command(enabled), true);
    if (read_post(w) != enabled)
        throw std::runtime_error("POST animation readback mismatch");
}
}
