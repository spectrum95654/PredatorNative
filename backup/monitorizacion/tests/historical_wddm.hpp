#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <cstdint>
namespace predator {
struct EngineKey { uint32_t high, low, phys, engine; std::wstring kind; };
std::optional<EngineKey> parse_engine(std::wstring_view name);
std::wstring luid_name(uint32_t high,uint32_t low);
}
