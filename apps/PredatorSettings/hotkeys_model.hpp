#pragma once
#include "predator/profile_cycle.hpp"
#include "predator/osd_protocol.hpp"
#include "predator/profile_reference.hpp"
#include "predator/power_protocol.hpp"
#include <cwchar>
#include <string>
#include <string_view>
#include <stdexcept>
namespace hotkeys_model {
namespace layout { inline constexpr int card_height=96,card_extra=card_height-63; }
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
inline PowerCardText power_card_text(predator::Profile p,predator::PowerSource source) noexcept {
 using predator::PowerSource;
 switch(source){
 case PowerSource::AC:{
  auto ref=power_reference_text(p);
  return {predator::power_source_name(source),ref,ref.cpu[0]!=0&&ref.gpu[0]!=0};
 }
 case PowerSource::UsbPd:return {predator::power_source_name(source),{},false};
 case PowerSource::Battery:{
  PowerReferenceText ref{};
  // Battery transition measurements support CPU limits only.
  if(p==predator::Profile::Eco||p==predator::Profile::Balanced)
   std::swprintf(ref.cpu.data(),ref.cpu.size(),L"CPU: PL1 %u W · PL2 %u W",p==predator::Profile::Eco?55u:80u,p==predator::Profile::Eco?50u:160u);
  return {predator::power_source_name(source),ref,false};
 }
 
 }
 return {L"—",{},false};
}
struct Preferences { unsigned profiles=predator::all_profiles_mask; unsigned eco_threshold=predator::default_eco_threshold; };
constexpr bool valid(Preferences p) noexcept {return predator::valid_profile_mask(p.profiles)&&predator::valid_eco_threshold(p.eco_threshold);}
inline std::string encode(Preferences p){if(!valid(p))throw std::invalid_argument("Hotkeys preferences");return "profiles="+std::to_string(p.profiles)+"\neco_threshold="+std::to_string(p.eco_threshold)+"\n";}
inline Preferences decode(std::string_view content){
 auto end=content.find('\n');if(end==content.npos)throw std::runtime_error("Invalid Hotkeys settings");
 auto extra=content.substr(end+1);content=content.substr(0,end+1);
 if(content.size()<10||content.size()>13||content.substr(0,9)!="profiles="||content.back()!='\n')throw std::runtime_error("Invalid Hotkeys settings");
 auto value=content.substr(9,content.size()-10);if(value.empty()||value.size()>2||value.find_first_not_of("0123456789")!=value.npos)throw std::runtime_error("Invalid profile mask");
 unsigned n=0;for(char c:value)n=n*10+static_cast<unsigned>(c-'0');Preferences p{n};if(!extra.empty()){constexpr std::string_view key="eco_threshold=";if(extra.size()<=key.size()||extra.substr(0,key.size())!=key||extra.back()!='\n')throw std::runtime_error("Invalid Eco threshold");auto v=extra.substr(key.size(),extra.size()-key.size()-1);if(v.empty()||v.size()>3||v.find_first_not_of("0123456789")!=v.npos)throw std::runtime_error("Invalid Eco threshold");p.eco_threshold=0;for(char c:v)p.eco_threshold=p.eco_threshold*10+static_cast<unsigned>(c-'0');}if(!valid(p))throw std::runtime_error("Invalid profile mask");return p;
}
inline constexpr const wchar_t* names[]={L"Eco",L"Silencioso",L"Equilibrado",L"Rendimiento",L"Turbo"};
constexpr predator::Profile from_tile(unsigned i) noexcept {return static_cast<predator::Profile>(4-i);}
}
