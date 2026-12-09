#pragma once
#include <array>
#include <cstdint>
namespace predator {
using LedReport=std::array<std::uint8_t,11>;
enum class LedTarget:std::uint8_t { Keyboard=0x21, Button=0x65, Lid=0x83 };
struct LedColor { std::uint8_t r,g,b; };
struct LedCaps { LedTarget target; unsigned zones; std::uint32_t modes; };
LedReport led_select(LedTarget target);
LedCaps parse_led_caps(const LedReport&,LedTarget);
void validate_led_targets(const LedReport&);
// Device firmware effect IDs, distinct from Acer software mode IDs.
enum class LedEffect : std::uint8_t { Static=2, Breathing=4, Neon=5, OperatingMode=6, Wave=7, Shifting=8, Zoom=9, Meteor=10, Twinkling=11 };
struct LedSettings { LedTarget target; unsigned mask; LedEffect effect; unsigned brightness,speed,direction; LedColor color; };
bool led_supports(const LedCaps&,LedEffect) noexcept;
LedReport led_effect(const LedSettings&);
// Encode actual hardware transmission, preserving saved static color when brightness is zero.
LedReport led_wire_effect(const LedSettings&, const LedCaps&);
LedReport led_static(LedTarget,unsigned mask,unsigned brightness,LedColor);
}
