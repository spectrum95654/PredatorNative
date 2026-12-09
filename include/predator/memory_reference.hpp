#pragma once
#include <array>
namespace predator {
// HWiNFO V5: reference measurements, never a live reading or setter.
struct MemoryStateReference {
 unsigned nominal_mt_s; double min_mhz,max_mhz;
 unsigned ratio,gear,tcl,trcd,trp,tras,trc,trfc,command_rate;
};
inline constexpr std::array<MemoryStateReference,2> memory_states{{
 {4000,1994.8,1995.48,20,4,32,32,32,64,153,320,2},
 {6400,3191.68,3192.384,32,2,52,51,51,102,153,510,2}
}};
inline constexpr unsigned reference_dimm_count=2, reference_dimm_gib=16;
inline constexpr wchar_t reference_dimm_model[]=L"Micron MTC8C1084S1VC64BD1 K";
inline constexpr double reference_vccclk_v=0.8472,reference_vccddq_v=0.8472,reference_vcciog_v=0.8472;
}
