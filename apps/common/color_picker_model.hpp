#pragma once
#include "predator/lighting_protocol.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

namespace color_picker::model {
using predator::LedColor;
struct Hsv { double h=0, s=0, v=0; };
inline double unit(double n) noexcept {return std::clamp(n,0.0,1.0);}
inline double hue(double h) noexcept {h=std::fmod(h,360.0);return h<0?h+360.0:h;}
inline unsigned char byte(double n) noexcept {return static_cast<unsigned char>(std::lround(unit(n)*255.0));}
inline LedColor rgb(Hsv x) noexcept {
 const double a=hue(x.h)/60.0,s=unit(x.s),v=unit(x.v),f=a-std::floor(a);
 const double p=v*(1-s),t=v*(1-s*(1-f)),q=v*(1-s*f);
 switch(static_cast<int>(a)) {
 case 0:return {byte(v),byte(t),byte(p)};case 1:return {byte(q),byte(v),byte(p)};
 case 2:return {byte(p),byte(v),byte(t)};case 3:return {byte(p),byte(q),byte(v)};
 case 4:return {byte(t),byte(p),byte(v)};default:return {byte(v),byte(p),byte(q)};
 }
}
inline Hsv hsv(LedColor c,double old_hue=0) noexcept {
 const double r=c.r/255.0,g=c.g/255.0,b=c.b/255.0,m=std::max({r,g,b}),d=m-std::min({r,g,b});
 Hsv x{hue(old_hue),m?d/m:0,m};
 if(d>0)x.h=hue(60*(m==r?(g-b)/d:m==g?(b-r)/d+2:(r-g)/d+4));
 return x;
}
inline std::optional<unsigned> component(std::wstring_view s) noexcept {
 if(s.empty()||s.size()>3)return std::nullopt;
 unsigned n=0;for(auto c:s){if(c<L'0'||c>L'9')return std::nullopt;n=n*10+static_cast<unsigned>(c-L'0');}
 return n<=255?std::optional<unsigned>{n}:std::nullopt;
}
inline std::optional<LedColor> hex(std::wstring_view s) noexcept {
 if(!s.empty()&&s.front()==L'#')s.remove_prefix(1);
 if(s.size()!=6)return std::nullopt;
 unsigned n=0;for(auto c:s){unsigned d;if(c>=L'0'&&c<=L'9')d=static_cast<unsigned>(c-L'0');else if(c>=L'A'&&c<=L'F')d=static_cast<unsigned>(c-L'A'+10);else if(c>=L'a'&&c<=L'f')d=static_cast<unsigned>(c-L'a'+10);else return std::nullopt;n=n*16+d;}
 return LedColor{static_cast<unsigned char>(n>>16),static_cast<unsigned char>(n>>8),static_cast<unsigned char>(n)};
}
inline constexpr std::array<unsigned,20> palette{0xff0000,0xff8000,0xffff00,0x00ff00,0x00ffff,0x0080ff,0x0000ff,0x8000ff,0xff00ff,0xffffff,0x800000,0x804000,0x808000,0x008000,0x008080,0x004080,0x000080,0x400080,0x800080,0x000000};
constexpr LedColor unpack(unsigned n) noexcept {return {static_cast<unsigned char>(n>>16),static_cast<unsigned char>(n>>8),static_cast<unsigned char>(n)};}
constexpr unsigned pixel(LedColor c) noexcept {return (static_cast<unsigned>(c.r)<<16)|(static_cast<unsigned>(c.g)<<8)|c.b;}
// DIB is B,G,R,0 in little-endian storage. Blend white to pure hue, then to black.
inline unsigned spectrum_pixel(LedColor pure,unsigned x,unsigned y,unsigned w,unsigned h) noexcept {
 const unsigned a=w-1,b=h-1,den=a*b;
 auto channel=[&](unsigned c){return ((255*(a-x)+c*x)*(b-y)+den/2)/den;};
 return (channel(pure.r)<<16)|(channel(pure.g)<<8)|channel(pure.b);
}
}
