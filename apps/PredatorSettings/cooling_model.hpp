#pragma once
#include <optional>
namespace predator::cooling {
enum class Mode { Auto, Maximum, Manual };
inline constexpr std::optional<Mode> mode(unsigned b) noexcept {
 switch(b){case 0x41:return Mode::Auto;case 0x82:return Mode::Maximum;case 0xc3:return Mode::Manual;default:return {};}
}
inline constexpr bool recognized(unsigned b) noexcept {return mode(b).has_value()||b==0x42||b==0x81||b==0x43||b==0xc1;}
inline constexpr bool percent(unsigned v) noexcept {return v>=50&&v<=100;}
struct Request {Mode mode;unsigned cpu=100,gpu=100;int channel=-1;};
inline constexpr bool valid(Request r) noexcept {return (r.channel==-1&&(r.mode==Mode::Auto||r.mode==Mode::Maximum))||(r.mode==Mode::Manual&&percent(r.cpu)&&percent(r.gpu)&&r.channel>=-1&&r.channel<=1);}
inline constexpr bool monitor(bool selected,bool minimized,bool closing) noexcept{return selected&&!minimized&&!closing;}
}
