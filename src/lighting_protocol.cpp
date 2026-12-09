#include "predator/lighting_protocol.hpp"
#include <stdexcept>
namespace predator {
static unsigned allowed(LedTarget t){switch(t){case LedTarget::Keyboard:return 15;case LedTarget::Button:case LedTarget::Lid:return 1;}throw std::invalid_argument("Invalid LED target");}
LedReport led_select(LedTarget t){allowed(t);return {0xa2,static_cast<std::uint8_t>(t)};}
void validate_led_targets(const LedReport& r){if(r[0]!=0xa1||r[1]!=3)throw std::runtime_error("Unexpected A1 target list");unsigned seen=0;for(unsigned i=2;i<5;++i){unsigned bit=r[i]==0x21?1:r[i]==0x65?2:r[i]==0x83?4:0;if(!bit||(seen&bit))throw std::runtime_error("Unexpected or duplicate target");seen|=bit;}if(seen!=7)throw std::runtime_error("Missing target");}
LedCaps parse_led_caps(const LedReport& r,LedTarget t){unsigned n=allowed(t)==15?4:1;if(r[0]!=0xa3||r[1]!=static_cast<std::uint8_t>(t)||r[4]!=n)throw std::runtime_error("Unexpected A3 capabilities");std::uint32_t modes=0;for(unsigned i=0;i<4;++i)modes|=std::uint32_t(r[5+i])<<(8*i);return {t,n,modes};}
bool led_supports(const LedCaps& c,LedEffect e) noexcept {
 unsigned n=static_cast<unsigned>(e);return n>=2&&n<=11&&n!=3&&(c.modes&(1u<<(n-1)))!=0;
}
LedReport led_effect(const LedSettings& s){
 unsigned a=allowed(s.target),n=static_cast<unsigned>(s.effect);
 if(!s.mask||(s.mask&~a)||s.brightness>100||s.direction>1||n<2||n>11||n==3)throw std::invalid_argument("Invalid LED parameters");
 if(s.target!=LedTarget::Keyboard&&n>=7)throw std::invalid_argument("Effect not supported by single-zone target");
 if(s.effect==LedEffect::Static){if(s.speed||s.direction)throw std::invalid_argument("Static requires speed/direction zero");}
 else if(s.effect==LedEffect::OperatingMode){if(s.brightness||s.speed||s.direction)throw std::invalid_argument("OPMODE requires zero brightness/speed/direction");}
 else if(s.speed<1||s.speed>(s.target==LedTarget::Keyboard?9u:5u))throw std::invalid_argument("Invalid effect speed");
 return {0xa4,static_cast<uint8_t>(s.target),static_cast<uint8_t>(n),static_cast<uint8_t>(s.brightness),static_cast<uint8_t>(s.speed),static_cast<uint8_t>(s.direction),s.color.r,s.color.g,s.color.b,static_cast<uint8_t>(s.mask),static_cast<uint8_t>(s.mask>>8)};
}
LedReport led_wire_effect(const LedSettings& s,const LedCaps& caps){
 auto r=led_effect(s);
 if(caps.target!=s.target||caps.zones!=(s.target==LedTarget::Keyboard?4u:1u)||!led_supports(caps,s.effect))throw std::runtime_error("Effect not advertised by firmware");
 if(s.effect==LedEffect::Static&&s.brightness==0){
  // The mode key may ignore zero brightness in static mode. Explicit off is
  // advertised by bit 0; do NOT use it on keyboard masks (off can ignore masks).
  r[6]=r[7]=r[8]=0;
  if(s.target==LedTarget::Button&&(caps.modes&1u))r[2]=1;
 }
 return r;
}
LedReport led_static(LedTarget t,unsigned mask,unsigned brightness,LedColor c){return led_effect({t,mask,LedEffect::Static,brightness,0,0,c});}
}
