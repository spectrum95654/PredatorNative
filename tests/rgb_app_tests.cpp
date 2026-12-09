#include "rgb_preferences.hpp"
#include <stdexcept>
#include <iostream>
using namespace rgb;
void check(bool b){if(!b)throw std::runtime_error("RGB app test failed");}
int main(){auto z=empty_zones();check(collect(z,{}).lights.empty());for(auto& a:z)a.enabled=true;auto p=collect(z,0);check(p.lights.size()==3&&p.lights[0].mask==15&&p.keyboard_timeout==0);z[1].light.color={1,2,3};p=collect(z,30);check(p.lights.size()==4);auto z2=expand(decode_hardware_preferences(encode_hardware_preferences(p)));for(size_t i=0;i<6;++i)check(z2[i].enabled&&led_effect(z2[i].light)==led_effect(z[i].light));z[4].enabled=false;check(!expand(collect(z,{}))[4].enabled);p.profile=Profile::Eco;try{validate_rgb(p);return 1;}catch(const std::invalid_argument&){}z[0].light.mask=3;try{collect(z,{});return 1;}catch(const std::invalid_argument&){}// A dynamic mode must produce one full-keyboard command, not four commands.
 for(auto effect:{LedEffect::Breathing,LedEffect::Neon,LedEffect::OperatingMode,LedEffect::Wave,LedEffect::Shifting,LedEffect::Zoom,LedEffect::Meteor,LedEffect::Twinkling}){
  auto all=empty_zones();for(unsigned i=0;i<4;++i){all[i].enabled=true;auto& l=all[i].light;l.effect=effect;l.speed=effect==LedEffect::OperatingMode?0:3;l.brightness=effect==LedEffect::OperatingMode?0:50;}
  auto g=collect(all,{});check(g.lights.size()==1&&g.lights[0].mask==15&&led_effect(g.lights[0])[9]==0x0f);
  auto loaded=expand(decode_hardware_preferences(encode_hardware_preferences(g)));check(collect(loaded,{}).lights.size()==1);
  HardwarePreferences split;for(unsigned i=0;i<4;++i)split.lights.push_back(all[i].light);check(canonical_rgb(split).lights.size()==1);
  all[3].enabled=false;try{collect(all,{});return 1;}catch(const std::invalid_argument&){}all[3].enabled=true;
  all[3].light.effect=LedEffect::Static;all[3].light.speed=0;try{collect(all,{});return 1;}catch(const std::invalid_argument&){}
  split.lights[3].color={9,8,7};try{canonical_rgb(split);return 1;}catch(const std::invalid_argument&){}
 }
 // v0.5.3: only Wave exposes direction; normalize legacy non-Wave values without changing the common protocol.
 for(auto effect:{LedEffect::Static,LedEffect::Breathing,LedEffect::Neon,LedEffect::OperatingMode,LedEffect::Wave,LedEffect::Shifting,LedEffect::Zoom,LedEffect::Meteor,LedEffect::Twinkling}){
  check(has_direction(effect)==(effect==LedEffect::Wave));
  auto a=empty_zones();for(unsigned i=0;i<4;++i){a[i].enabled=true;auto& l=a[i].light;l.effect=effect;l.speed=effect==LedEffect::Static||effect==LedEffect::OperatingMode?0:3;l.brightness=effect==LedEffect::OperatingMode?0:50;l.direction=l.speed?1:0;}
  auto g=collect(a,{});check(g.lights.size()==1&&g.lights[0].mask==15&&led_effect(g.lights[0])[5]==(effect==LedEffect::Wave?1:0));
  HardwarePreferences legacy;auto light=a[0].light;light.mask=15;legacy.lights.push_back(light);
  auto canonical=canonical_rgb(decode_hardware_preferences(encode_hardware_preferences(legacy)));check(canonical.lights[0].direction==(effect==LedEffect::Wave?1u:0u));
  check(expand(legacy)[0].light.direction==canonical.lights[0].direction);
 }
 for(auto target:{LedTarget::Button,LedTarget::Lid}){HardwarePreferences legacy;legacy.lights.push_back({target,1,LedEffect::Neon,50,3,1,{1,2,3}});check(canonical_rgb(legacy).lights[0].direction==0);}
 // Static colors may remain independent. Separate timer metadata must roundtrip.
 auto all=empty_zones();for(unsigned i=0;i<4;++i){all[i].enabled=true;all[i].light.color={static_cast<uint8_t>(i+1),0,0};}auto stat=collect(all,30);check(stat.lights.size()==4&&stat.keyboard_timeout==30);
 auto restored=decode_hardware_preferences(encode_hardware_preferences(stat));check(canonical_rgb(restored).keyboard_timeout==30);
 auto init=keyboard_init();check(init[0]==0xa0&&init[2]==0xa0&&init[3]==0);init[2]=0xe0;validate_keyboard_init(init);init[3]=1;try{validate_keyboard_init(init);return 1;}catch(const std::runtime_error&){}
 auto malformed=keyboard_read();try{decode_keyboard(malformed);return 1;}catch(const std::runtime_error& e){check(std::string(e.what()).find("A0 00 A0 0A")!=std::string::npos);}
 // Button has no independent brightness UI; normalize old preferences, preserve exact RGB.
 for(unsigned b:{0u,10u,50u,100u}){HardwarePreferences old;old.lights.push_back({LedTarget::Button,1,LedEffect::Static,b,0,0,{4,4,4}});auto normalized=canonical_rgb(old);check(normalized.lights[0].brightness==100);check(led_wire_effect(normalized.lights[0],{LedTarget::Button,1,0x3b})==LedReport{0xa4,0x65,2,100,0,0,4,4,4,1,0});check(expand(old)[4].light.brightness==100);}
 HardwarePreferences black;black.lights.push_back({LedTarget::Button,1,LedEffect::Static,100,0,0,{0,0,0}});check(led_wire_effect(canonical_rgb(black).lights[0],{LedTarget::Button,1,0x3b})==LedReport{0xa4,0x65,2,100,0,0,0,0,0,1,0});
 check(button_brightness(LedEffect::OperatingMode)==0&&button_brightness(LedEffect::Neon)==100);
 check(keyboard_write(50,30)==Report{0xa0,0,0xa0,0x0a,0,1,2,1,0,50,0,30,0});
 check(keyboard_write(50,0)==Report{0xa0,0,0xa0,0x0a,0,1,2,1,0,50,0,0,0});
 std::cout<<"RGB preferences: independent zones, merge, round-trip, scope validation\n";}
