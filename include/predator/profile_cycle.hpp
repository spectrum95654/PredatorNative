#pragma once
#include "predator/protocol.hpp"
namespace predator {
// Exact order tested by AcerEC_Prueba_Boton_Ciclo_V5 on conventional AC.
struct ProfileTransition { Profile before, after; };
constexpr std::optional<Profile> next_ac_profile(Profile current) noexcept {
 switch(current){
 case Profile::Balanced: return Profile::Performance;
 case Profile::Performance: return Profile::Turbo;
 case Profile::Turbo: return Profile::Eco;
 case Profile::Eco: return Profile::Quiet;
 case Profile::Quiet: return Profile::Balanced;
 }
 return std::nullopt;
}
// Availability as observed in original Acer UI; 00 with AC online is unrecognized.
constexpr bool profile_available(Profile p,uint8_t hid_ac,uint8_t windows_ac) noexcept {
 if(static_cast<unsigned>(p)>4)return false;
 if(hid_ac==1&&windows_ac==1)return true;
 if((hid_ac==0&&windows_ac==0)||(hid_ac==4&&windows_ac==1))return p==Profile::Eco||p==Profile::Balanced;
 return false;
}
// Conservative write guards from historical tests; not claimed as OEM thresholds.
constexpr bool profile_write_allowed(Profile p,uint8_t hid_ac,uint8_t windows_ac,uint8_t battery) noexcept {
 if(!profile_available(p,hid_ac,windows_ac))return false;
 if(p==Profile::Turbo)return battery>=50&&battery<=100;
 if(p==Profile::Eco&&hid_ac!=1)return battery>=30&&battery<=100;
 return true;
}
constexpr unsigned all_profiles_mask=0x1f;
constexpr unsigned profile_bit(Profile p) noexcept {return static_cast<unsigned>(p)<5?1u<<static_cast<unsigned>(p):0u;}
constexpr bool valid_profile_mask(unsigned mask) noexcept {return mask!=0&&(mask&~all_profiles_mask)==0;}
constexpr std::optional<Profile> next_available_profile(Profile current,uint8_t hid_ac,uint8_t windows_ac,uint8_t battery,unsigned mask=all_profiles_mask) noexcept {
 if(!valid_profile_mask(mask))return {};
 auto candidate=next_ac_profile(current);
 for(unsigned n=0;n<4&&candidate;++n){
  if(*candidate==current)return std::nullopt;
  if((mask&profile_bit(*candidate))&&profile_write_allowed(*candidate,hid_ac,windows_ac,battery))return candidate;
  candidate=next_ac_profile(*candidate);
 }
 return std::nullopt;
}
// Conservative test envelope, not official Acer restrictions. HID 01 = conventional AC.
constexpr bool ac_cycle_allowed(uint8_t hid_ac, uint8_t windows_ac, uint8_t battery) noexcept {
 return hid_ac==1 && windows_ac==1 && battery>=50 && battery<=100;
}
}
