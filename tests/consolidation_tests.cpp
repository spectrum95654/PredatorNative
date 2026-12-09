#include "predator/profile_cycle.hpp"
#include "predator/resources.hpp"
#include "predator/config.hpp"
#include <stdexcept>
#include <set>
#include <iostream>
using namespace predator;
void check(bool b){if(!b)throw std::runtime_error("consolidation test");}
int main(){
 for(unsigned i=0;i<5;++i){auto p=static_cast<Profile>(i);check(profile_available(p,1,1));check(profile_available(p,0,0)==(i==2||i==4));check(profile_available(p,4,1)==(i==2||i==4));check(!profile_available(p,0,1));check(!profile_available(p,4,0));check(!profile_available(p,255,1));check(!profile_available(p,1,255));check(next_available_profile(p,1,1,100)==next_ac_profile(p));}
 for(auto raw:{0,4}){uint8_t ac=raw==4?1:0;check(next_available_profile(Profile::Eco,raw,ac,100)==Profile::Balanced);check(next_available_profile(Profile::Balanced,raw,ac,100)==Profile::Eco);check(!next_available_profile(Profile::Balanced,raw,ac,29));check(next_available_profile(Profile::Turbo,raw,ac,29)==Profile::Balanced);check(!profile_write_allowed(Profile::Quiet,raw,ac,100));}
 check(next_available_profile(Profile::Performance,1,1,49)==Profile::Eco);check(!next_available_profile(Profile::Eco,0,1,100));check(!next_available_profile(static_cast<Profile>(255),1,1,100));
 std::set<std::wstring> names;unsigned icons=0,logos=0;for(auto& r:graphic_catalog()){names.insert(r.relative_path);if(r.kind==GraphicKind::ProfileIcon)++icons;else ++logos;}check(names.size()==33&&icons==19&&logos==14);for(unsigned i=0;i<5;++i)check(names.count(profile_icon({},static_cast<Profile>(i)).generic_wstring())==1);
 HardwarePreferences saved;saved.profile=Profile::Eco;saved.fans=FanPreference{FanPreferenceMode::ManualBoth,61,73};saved.lights={{LedTarget::Keyboard,1,LedEffect::Static,50,0,0,{1,2,3}},{LedTarget::Lid,1,LedEffect::Neon,70,3,1,{4,5,6}}};saved.keyboard_timeout=0;saved.battery_limit=false;saved.usb=UsbCharge{true,20};saved.overdrive=true;saved.mux=MuxMode::Automatic;
 auto encoded=encode_hardware_preferences(saved);auto decoded=decode_hardware_preferences(encoded);check(encode_hardware_preferences(decoded)==encoded);check(decoded.battery_limit&&!*decoded.battery_limit&&decoded.keyboard_timeout&&*decoded.keyboard_timeout==0);check(encode_hardware_preferences(decode_hardware_preferences("hardware_version=1\n"))=="hardware_version=1\n");
 for(auto invalid:{"hardware_version=1\nprofile=256\n","hardware_version=1\nbattery_limit=0\nbattery_limit=1\n","hardware_version=1\nusb=1,15\n","hardware_version=1\nlight=33,1,2,100,0,0,256,0,0\n","hardware_version=1\nlight=33,1,2,100,0,0,0,0,0\nlight=33,1,2,100,0,0,0,0,0\n"}){bool rejected=false;try{decode_hardware_preferences(invalid);}catch(...){rejected=true;}check(rejected);}
 std::cout<<"OK: source policy, cyclic skip, guards, resource catalog\n";
}
