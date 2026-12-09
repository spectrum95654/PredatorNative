#pragma once
#include "predator/profile_cycle.hpp"
#include "predator/osd_protocol.hpp"
#include <functional>
#include <cstddef>
namespace predator {
// PredatorLaunch is a semantic event from a verified external provider, not a HID decode.
enum class ButtonEvent { ProfileCycle, PredatorLaunch };
enum class ButtonResult { Timeout, ProfileChanged, ProfileBlocked, PredatorRequested, NoHandler };
struct ButtonCallbacks {
 // Called only after a confirmed profile transition. Host can post to its OSD/UI thread.
 std::function<void(ProfileTransition,OsdState)> profile_changed;
 // Host owns application launch, window activation and single-instance policy.
 std::function<void()> open_application;
};
using ProfileCycleAction=std::function<std::optional<ProfileTransition>()>;
// Synchronous, invokes callbacks on the calling thread. No hardware dependency.
ButtonResult dispatch_button(ButtonEvent,const ButtonCallbacks&,const ProfileCycleAction&);
}
