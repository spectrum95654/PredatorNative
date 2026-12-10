#pragma once
#include <optional>
namespace predator::cooling {
enum class Mode { Auto, Maximum, Manual };
inline constexpr std::optional<Mode> mode(unsigned b) noexcept {
 switch(b){case 0x41:return Mode::Auto;case 0x82:return Mode::Maximum;case 0x43:case 0xc1:case 0xc3:return Mode::Manual;default:return {};}
}
inline constexpr bool recognized(unsigned b) noexcept {return mode(b).has_value()||b==0x42||b==0x81;}
inline constexpr unsigned manual_mask(unsigned b) noexcept {return b==0x43?1:b==0xc1?2:b==0xc3?3:0;}
inline constexpr unsigned manual_behavior(unsigned mask) noexcept {return mask==1?0x43:mask==2?0xc1:mask==3?0xc3:0x41;}
inline constexpr bool percent(unsigned v) noexcept {return v<=100;}
struct Request {Mode mode;unsigned cpu=100,gpu=100;int channel=-1;unsigned mask=3,expected=0;};
inline constexpr bool valid(Request r) noexcept {
 if(r.expected&&!recognized(r.expected))return false;
 if(r.mode==Mode::Auto||r.mode==Mode::Maximum)return r.channel==-1;
 if(r.mode!=Mode::Manual||!percent(r.cpu)||!percent(r.gpu)||r.mask<1||r.mask>3||r.channel< -1||r.channel>1)return false;
 return r.channel<0||((r.mask&(1u<<r.channel))!=0&&(!r.expected||manual_mask(r.expected)==r.mask));
}
inline constexpr bool monitor(bool selected,bool minimized,bool closing) noexcept{return selected&&!minimized&&!closing;}
inline constexpr int panel_height(bool manual) noexcept{return manual?335:212;}
}
