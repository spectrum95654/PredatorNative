#pragma once
#include <cstdint>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>
namespace predator {
struct Adapter{std::wstring luid,name;uint32_t vendor,device,flags;uint64_t dedicated_capacity,shared_limit;};
struct GpuUsage{std::wstring luid,kind;uint32_t phys,engine;double busiest;};
struct GpuMemory{std::wstring luid;uint32_t phys;uint64_t dedicated,shared,committed;};
struct GraphicsSample{std::vector<GpuUsage> activity;std::vector<GpuMemory> memory;size_t parsed=0,rejected=0,untyped=0;};
std::vector<Adapter> adapters();GraphicsSample graphics_sample();
}

namespace predator {struct GpuOverview{Adapter adapter;std::optional<double> busiest_percent;std::vector<GpuMemory> memory;std::optional<uint16_t> temperature_c;};struct GraphicsOverview{std::vector<GpuOverview> adapters;GraphicsSample raw;};GraphicsOverview graphics_overview(bool include_gpu_temperature=false);}
