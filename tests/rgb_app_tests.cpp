#include "rgb_preferences.hpp"
#include <stdexcept>
#include <iostream>
using namespace rgb;
void check(bool b){if(!b)throw std::runtime_error("RGB app test failed");}
int main(){auto z=empty_zones();check(collect(z,{}).lights.empty());for(auto& a:z)a.enabled=true;auto p=collect(z,0);check(p.lights.size()==3&&p.lights[0].mask==15&&p.keyboard_timeout==0);z[1].light.color={1,2,3};p=collect(z,30);check(p.lights.size()==4);auto z2=expand(decode_hardware_preferences(encode_hardware_preferences(p)));for(size_t i=0;i<6;++i)check(z2[i].enabled&&led_effect(z2[i].light)==led_effect(z[i].light));z[4].enabled=false;check(!expand(collect(z,{}))[4].enabled);p.profile=Profile::Eco;try{validate_rgb(p);return 1;}catch(const std::invalid_argument&){}z[0].light.mask=3;try{collect(z,{});return 1;}catch(const std::invalid_argument&){}std::cout<<"RGB preferences: independent zones, merge, round-trip, scope validation\n";}
