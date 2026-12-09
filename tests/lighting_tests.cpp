#include "predator/lighting_protocol.hpp"
#include <stdexcept>
#include <cstdlib>
using namespace predator;
void check(bool ok){if(!ok)std::exit(1);}
int main(){validate_led_targets({0xa1,3,0x65,0x21,0x83});auto c=parse_led_caps({0xa3,0x21,1,9,4,0xfb,7},LedTarget::Keyboard);check(c.zones==4&&c.modes==0x7fb);for(unsigned m:{1u,2u,4u,8u,15u})check(led_static(LedTarget::Keyboard,m,50,{255,0,0})==LedReport{0xa4,0x21,2,50,0,0,255,0,0,static_cast<uint8_t>(m),0});for(auto t:{LedTarget::Button,LedTarget::Lid}){check(led_select(t)[1]==static_cast<uint8_t>(t));check(led_static(t,1,100,{0,0,255})[8]==255);try{led_static(t,2,100,{0,0,0});return 1;}catch(const std::invalid_argument&){} }try{led_static(LedTarget::Keyboard,1,101,{0,0,0});return 1;}catch(const std::invalid_argument&){}try{validate_led_targets({0xa1,3,0x65,0x65,0x83});return 1;}catch(const std::runtime_error&){}// Wire-only off handling keeps saved RGB while using the advertised mode on the button.
 LedSettings button{LedTarget::Button,1,LedEffect::Static,0,0,0,{255,20,80}};
 LedCaps button_caps{LedTarget::Button,1,0x3b};
 check(led_effect(button)[2]==2&&led_effect(button)[6]==255);
 check(led_wire_effect(button,button_caps)==LedReport{0xa4,0x65,1,0,0,0,0,0,0,1,0});
 button_caps.modes=0x3a;check(led_wire_effect(button,button_caps)==LedReport{0xa4,0x65,2,0,0,0,0,0,0,1,0});
 button.brightness=50;check(led_wire_effect(button,button_caps)==led_effect(button));
 LedSettings partial{LedTarget::Keyboard,2,LedEffect::Static,0,0,0,{255,20,80}};
 check(led_wire_effect(partial,c)==LedReport{0xa4,0x21,2,0,0,0,0,0,0,2,0});
 try{led_wire_effect(button,c);return 1;}catch(const std::runtime_error&){}
 return 0;}
