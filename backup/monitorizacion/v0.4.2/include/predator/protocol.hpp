#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
namespace predator {
enum class Profile : uint8_t { Turbo=0, Performance=1, Balanced=2, Quiet=3, Eco=4 };
using Report=std::array<uint8_t,65>;
constexpr bool is_profile_button_report(const uint8_t* bytes,std::size_t count) noexcept {
 return bytes && count==3 && bytes[0]==0x04 && bytes[1]==0x85 && bytes[2]==0xff;
}
Report profile_read();
Report profile_write(Profile p);
std::optional<Profile> parse_profile(const Report& r);
const wchar_t* profile_name(Profile p);
// Legacy helper: assumes AC=1 is conventional, not PD. Use profile_write_allowed for new code.
bool profile_allowed(Profile p, uint8_t ac, uint8_t battery);
std::optional<uint16_t> sensor_value(uint64_t raw, bool temperature);
struct EngineKey { uint32_t high, low, phys, engine; std::wstring kind; };
std::optional<EngineKey> parse_engine(std::wstring_view name);
std::wstring luid_name(uint32_t high,uint32_t low);
}
