#pragma once
#include <cstdint>
#include <optional>
#include "predator/lighting_protocol.hpp"
namespace rgb {
struct BrightnessRoute {bool a4,a0;};
// Experimental routing only for explicit GUI edits, not startup/import/general power.
constexpr BrightnessRoute brightness_route(bool experimental,predator::LedTarget target,bool brightness_only) noexcept {
 if(!experimental)return {true,false};
 switch(target){
 case predator::LedTarget::Keyboard:
 case predator::LedTarget::Button:
 case predator::LedTarget::Lid:
  // Same verified EC keyboard command for each experimental origin. No target-specific A0 command is known.
  return {!brightness_only,true};
 }
 return {true,false};
}
// A0 readback verifies the keyboard EC setting, not auxiliary brightness.
constexpr bool remember_a0_only(predator::LedTarget target) noexcept {
 return target==predator::LedTarget::Keyboard;
}

// Only verified hardware values may be displayed or toggled.
inline std::optional<bool> timer_switch_value(std::optional<unsigned> observed, bool verifying) noexcept {
 if(verifying || !observed || (*observed != 0 && *observed != 30)) return {};
 return *observed == 30;
}
inline std::optional<unsigned> timer_switch_request(std::optional<unsigned> observed, bool unsaved) noexcept {
 const auto value = timer_switch_value(observed, false);
 if(!value) return {};
 return unsaved ? *observed : (*value ? 0u : 30u);
}

// UI-thread only. A single deadline coalesces edits; a stale WM_TIMER cannot
// consume a newer edit early. No periodic timer is required while idle.
class EditQueue {
 unsigned pending_ = 0;
 std::uint64_t deadline_ = 0;
public:
 static constexpr std::uint64_t delay_ms = 300;
 bool pending() const noexcept { return pending_ != 0; }
 bool mark(unsigned page, std::uint64_t now) noexcept {
  if(page >= 3) return false;
  pending_ |= 1u << page;
  deadline_ = now + delay_ms;
  return true;
 }
 unsigned remaining(std::uint64_t now) const noexcept {
  return pending() && now < deadline_ ? static_cast<unsigned>(deadline_ - now) : 0;
 }
 unsigned take(std::uint64_t now, bool force = false) noexcept {
  if(!force && remaining(now)) return 0;
  const auto result = pending_;
  pending_ = 0;
  return result;
 }
};
}
