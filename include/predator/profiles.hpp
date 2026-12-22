#pragma once
#include "predator/protocol.hpp"
#include "predator/profile_reference.hpp"
#include "predator/profile_cycle.hpp"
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
std::optional<ProfileTransition> apply_automatic_profile(unsigned threshold);
std::optional<ProfileTransition> cycle_profile(unsigned mask = all_profiles_mask);
}
