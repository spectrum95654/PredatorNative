#pragma once
#include "predator/config.hpp"
#include <array>
#include <string_view>
#include <optional>
namespace rgb {
using namespace predator;
struct Zone { bool enabled=false; LedSettings light; };
using Zones=std::array<Zone,6>;
constexpr bool has_direction(LedEffect effect) noexcept { return effect==LedEffect::Wave; }
constexpr unsigned speed_max(LedTarget target) noexcept {return target==LedTarget::Keyboard?9u:5u;}
constexpr bool has_speed(LedEffect effect) noexcept {return effect!=LedEffect::Static&&effect!=LedEffect::OperatingMode;}
constexpr bool same_color(LedColor a,LedColor b) noexcept {return a.r==b.r&&a.g==b.g&&a.b==b.b;}
std::optional<LedColor> parse_hex_color(std::wstring_view text) noexcept;
std::optional<unsigned> parse_slider_value(std::wstring_view text,unsigned lo,unsigned hi) noexcept;
constexpr size_t target_index(LedTarget target) noexcept {return target==LedTarget::Keyboard?0u:target==LedTarget::Button?1u:2u;}
unsigned editor_brightness(const HardwarePreferences&,const LedSettings&) noexcept;
Zones empty_zones();
Zones expand(const HardwarePreferences&);
HardwarePreferences collect(const Zones&,std::optional<unsigned> timeout);
HardwarePreferences canonical_rgb(const HardwarePreferences&);
void validate_rgb(const HardwarePreferences&);
HardwarePreferences replace_target(const HardwarePreferences& saved,const HardwarePreferences& desired,LedTarget target);
// Legacy timer metadata is ignored; only RGB is persisted by the editor.
HardwarePreferences load_rgb_preferences(const std::filesystem::path&);
bool save_rgb_on_close(const std::filesystem::path&,const HardwarePreferences& initial,const HardwarePreferences& applied);
bool same_target(const HardwarePreferences& saved,const HardwarePreferences& desired,LedTarget target);
}
