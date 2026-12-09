#include "predator/lighting_protocol.hpp"
#include <stdexcept>
#include <cstdlib>
using namespace predator;
void check(bool ok){if(!ok)std::exit(1);}
int main(){validate_led_targets({0xa1,3,0x65,0x21,0x83});auto c=parse_led_caps({0xa3,0x21,1,9,4,0xfb,7},LedTarget::Keyboard);check(c.zones==4&&c.modes==0x7fb);for(unsigned m:{1u,2u,4u,8u,15u})check(led_static(LedTarget::Keyboard,m,50,{255,0,0})==LedReport{0xa4,0x21,2,50,0,0,255,0,0,static_cast<uint8_t>(m),0});for(auto t:{LedTarget::Button,LedTarget::Lid}){check(led_select(t)[1]==static_cast<uint8_t>(t));check(led_static(t,1,100,{0,0,255})[8]==255);try{led_static(t,2,100,{0,0,0});return 1;}catch(const std::invalid_argument&){} }try{led_static(LedTarget::Keyboard,1,101,{0,0,0});return 1;}catch(const std::invalid_argument&){}try{validate_led_targets({0xa1,3,0x65,0x65,0x83});return 1;}catch(const std::runtime_error&){}return 0;}
