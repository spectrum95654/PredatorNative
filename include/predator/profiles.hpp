#pragma once
#include "predator/protocol.hpp"
#include "predator/profile_reference.hpp"
#include "predator/profile_cycle.hpp"
#include <windows.h>
namespace predator {Profile get_profile();void set_profile(Profile p);
// Unified cycle for recognized sources. Returns no transition if no alternative is allowed.
std::optional<ProfileTransition> cycle_profile();
// Historical V5 diagnostic path, restricted to original test envelope.
std::optional<ProfileTransition> cycle_profile_on_ac();}
