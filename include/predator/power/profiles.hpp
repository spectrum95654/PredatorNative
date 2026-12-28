#pragma once
#include "predator/protocol/protocol.hpp"
#include "predator/power/profile_reference.hpp"
#include "predator/power/profile_cycle.hpp"
#include <windows.h>

namespace predator {
Profile get_profile();
bool set_profile(Profile p);

// Unified cycle for recognized sources. Returns no transition if no alternative is allowed.
struct ProfileStatus {
    Profile current;
    unsigned available;
    PowerSource source;
    uint8_t battery = 0xff;
};

ProfileStatus profile_status();
// `observed` receives the source used for the decision, so callers need no second EC query.
std::optional<ProfileTransition> apply_automatic_profile(unsigned threshold,
                                                         std::optional<PowerSource> *observed = nullptr,
                                                         std::optional<Profile> *current = nullptr);
std::optional<ProfileTransition> cycle_profile(unsigned mask = all_profiles_mask);
}
