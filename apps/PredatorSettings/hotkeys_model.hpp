#pragma once
#include "predator/profile_cycle.hpp"
#include "predator/osd_protocol.hpp"
#include "predator/profile_reference.hpp"
#include "predator/power_protocol.hpp"
#include <cwchar>
namespace hotkeys_model {
namespace layout { inline constexpr int card_height=87,card_extra=card_height-63; }
// UI-only formatting of the recorded CA limits; no sensor queries or heap allocation.
struct PowerReferenceText {std::array<wchar_t,64> cpu{},gpu{};};
inline PowerReferenceText power_reference_text(predator::Profile p) noexcept {
 PowerReferenceText t{};const auto* r=predator::profile_reference(p);if(!r)return t;
 std::swprintf(t.cpu.data(),t.cpu.size(),L"CPU: PL1 %u W · PL2 %u W",r->pl1_dynamic_w,r->pl2_dynamic_w);
 const auto lo=static_cast<unsigned>(r->gpu_min_w()*100.0+0.5),hi=static_cast<unsigned>(r->gpu_max_w()*100.0+0.5);
 if(lo==hi&&lo%100==0)std::swprintf(t.gpu.data(),t.gpu.size(),L"GPU: %u W",lo/100);
 else if(lo==hi)std::swprintf(t.gpu.data(),t.gpu.size(),L"GPU: %u,%02u W",lo/100,lo%100);
 else std::swprintf(t.gpu.data(),t.gpu.size(),L"GPU: %u,%02u–%u,%02u W",lo/100,lo%100,hi/100,hi%100);
 return t;
}
// References by confirmed power source; never extrapolate CA GPU to battery or PD.
struct PowerCardText {
 const wchar_t* source;
 PowerReferenceText reference;
 bool has_ac_reference;
};
inline PowerCardText power_card_text(predator::Profile p,uint8_t hid_ac,uint8_t windows_ac) noexcept {
 using predator::PowerSource;
 switch(predator::confirmed_power_source(hid_ac,windows_ac)){
 case PowerSource::ConventionalAc:{
  auto ref=power_reference_text(p);
  return {L"CA convencional",ref,ref.cpu[0]!=0&&ref.gpu[0]!=0};
 }
 case PowerSource::UsbPd:return {L"USB-C PD reconocido",{},false};
 case PowerSource::BatteryOrUnrecognized:{
  PowerReferenceText ref{};
  // Transition capture 20261208-194251, +5 s and final; CPU only.
  if(p==predator::Profile::Eco||p==predator::Profile::Balanced)
   std::swprintf(ref.cpu.data(),ref.cpu.size(),L"CPU: PL1 %u W · PL2 %u W",p==predator::Profile::Eco?55u:80u,p==predator::Profile::Eco?50u:160u);
  return {L"Batería / sin CA reconocida",ref,false};
 }
 default:return {L"Alimentación no verificada",{},false};
 }
}
struct Preferences { unsigned profiles=predator::all_profiles_mask, osd=31, action=0;bool tray=true; };
constexpr bool valid(Preferences p) noexcept {return predator::valid_profile_mask(p.profiles)&&p.osd<=31&&p.action<=2;}
constexpr unsigned osd_bit(predator::OsdState s) noexcept {
 using S=predator::OsdState;switch(s){case S::Turbo:case S::Performance:case S::Balanced:case S::Quiet:case S::Eco:return 1;
 case S::CapsOn:case S::CapsOff:return 2;case S::NumOn:case S::NumOff:return 4;
 case S::MicMuted:case S::MicActive:return 8;case S::TouchpadOff:case S::TouchpadOn:return 16;}return 0;
}
constexpr bool osd_enabled(Preferences p,predator::OsdState s) noexcept {return (p.osd&osd_bit(s))!=0;}
inline constexpr const wchar_t* names[]={L"Eco",L"Silencioso",L"Equilibrado",L"Rendimiento",L"Turbo"};
constexpr predator::Profile from_tile(unsigned i) noexcept {return static_cast<predator::Profile>(4-i);}
}
