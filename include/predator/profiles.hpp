#pragma once
#include "predator/protocol.hpp"
#include "predator/profile_reference.hpp"
#include "predator/profile_cycle.hpp"
#include <windows.h>
namespace predator {Profile get_profile();void set_profile(Profile p);
// Unified cycle for recognized sources. Returns no transition if no alternative is allowed.
struct ProfileStatus {
 Profile current;unsigned available;
 uint8_t hid_ac=0xff,windows_ac=0xff;
};
ProfileStatus profile_status();
std::optional<ProfileTransition> cycle_profile(unsigned mask=all_profiles_mask);
// Historical V5 diagnostic path, restricted to original test envelope.
std::optional<ProfileTransition> cycle_profile_on_ac();}
