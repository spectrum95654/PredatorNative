#include "predator/power/profiles.hpp"
#include "predator/input/hid.hpp"
#include "predator/core/platform.hpp"
#include "predator/protocol/power_protocol.hpp"
#include <stdexcept>

namespace predator {
namespace {
Profile read(HidCollection &h) {
    auto p = parse_profile(h.exchange(profile_read()));
    if (!p)
        throw std::runtime_error("Unexpected profile response");
    return *p;
}

void write_and_verify(HidCollection &h, Profile p) {
    h.exchange(profile_write(p));
    Sleep(100);
    if (read(h) != p)
        throw std::runtime_error("Profile readback mismatch");
}

struct Source {
    PowerSource kind;
    uint8_t battery;
};

Source source(HidCollection &h) {
    auto p = power_status();
    // Windows offline is already conclusive: no EC query on battery.
    if (p.ACLineStatus == 0)
        return {PowerSource::Battery, p.BatteryLifePercent};
    auto raw = parse_ac_status(h.exchange(ac_status_request()));
    if (!raw)
        throw std::runtime_error("Unexpected GetACStatus response");
    auto kind = confirmed_power_source(*raw, p.ACLineStatus);
    if (!kind)
        throw std::runtime_error("Power source read failed");
    return {*kind, p.BatteryLifePercent};
}
}

Profile get_profile() {
    OperationLock lock;
    HidCollection h;
    return read(h);
}

bool set_profile(Profile p) {
    OperationLock lock;
    HidCollection h;
    const auto initial = source(h);
    if (!profile_available(p, initial.kind))
        throw std::runtime_error("Profile incompatible with power source");
    if (read(h) == p)
        return false;
    write_and_verify(h, p);
    return true;
}

ProfileStatus profile_status() {
    OperationLock lock;
    HidCollection h;
    const auto power = source(h);
    return {read(h), available_profiles(power.kind), power.kind, power.battery};
}

std::optional<ProfileTransition> cycle_profile(unsigned mask) {
    OperationLock lock;
    HidCollection h;
    const auto initial = source(h);
    const auto before = read(h);
    const auto next = next_available_profile(before, initial.kind, mask);
    if (!next)
        return {};
    write_and_verify(h, *next);
    return ProfileTransition{before, *next};
}

std::optional<ProfileTransition> apply_automatic_profile(unsigned threshold,
                                                         std::optional<PowerSource> *observed,
                                                         std::optional<Profile> *current) {
    if (!valid_eco_threshold(threshold))
        throw std::invalid_argument("Eco threshold");
    OperationLock lock;
    HidCollection h;
    const auto power = source(h);
    if (observed)
        *observed = power.kind;
    const auto before = read(h);
    if (current)
        *current = before;
    auto target = automatic_profile(before, power.kind, power.battery, threshold);
    if (!target)
        return {};
    write_and_verify(h, *target);
    if (current)
        *current = *target;
    return ProfileTransition{before, *target};
}
}
