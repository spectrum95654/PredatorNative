#pragma once
#include "predator/profile_cycle.hpp"
#include "predator/osd_protocol.hpp"
namespace hotkeys_model {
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
