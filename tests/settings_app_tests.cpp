#include "settings_model.hpp"
#include "predator/battery.hpp"
#include <cmath>
#include <stdexcept>
#include <iostream>
using namespace predator;
using namespace predator::settings;
void check(bool ok){if(!ok)throw std::runtime_error("settings test failed");}
template<class F> void reject(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("invalid setting accepted");}
int main(){
 check(post_animation_command(false)==0x0006);check(post_animation_command(true)==0x0106);
 check(!decode_post_animation(0));check(decode_post_animation(0x100));
 for(auto raw:{2ULL,0x101ULL,0x200ULL,0xff00ULL,0x10000ULL})reject([raw]{decode_post_animation(raw);});
 check(!valid(Field::PostAnimation,2));
 check(layout::client_height(false,false,false)==273);
 check(layout::client_height(false,false,true)==352);
 check(layout::client_height(false,true,false)==376);
 check(layout::client_height(true)==446);
 check(layout::panel_height>=layout::telemetry_top+2*layout::telemetry_step+layout::telemetry_height);

 check(battery_cycle_count(16)==16);check(!battery_cycle_count(0));check(!battery_cycle_count(0xffffffffu));
 check(!battery_temperature_c(0));check(!battery_temperature_c(0xffffffffu));check(!battery_temperature_c(1000));
 check(std::abs(*battery_temperature_c(2982)-25.05)<0.001);
 for(int i=0;i<3;++i){auto m=mux_mode(i);check(mux_index(m)==i);check(mux_command(m)==static_cast<unsigned>((i+1)*256+2));}
 for(int i=0;i<4;++i){auto u=usb_mode(i);check(usb_index(u)==i);check(usb_index(decode_usb(usb_command(u)&~255ULL))==i);}
 check(!usb_mode(0).enabled&&usb_mode(0).cutoff==30);check(usb_index({false,10})==0);check(usb_index({false,20})==0);
 reject([]{mux_mode(-1);});reject([]{mux_mode(3);});reject([]{usb_mode(4);});reject([]{usb_index({true,0});});
 for(auto f:{Field::Mux,Field::Battery,Field::Usb,Field::Overdrive,Field::PostAnimation}){check(can_apply(f,0,1,false,true));check(!can_apply(f,0,0,false,true));check(!can_apply(f,std::nullopt,1,false,true));check(!can_apply(f,0,1,true,true));check(!can_apply(f,0,1,false,false));check(!can_apply(f,0,-1,false,true));check(!can_apply(f,99,1,false,true));}
 check(!valid(Field::Battery,2));check(!valid(Field::Overdrive,2));check(!valid(Field::Mux,3));check(!valid(Field::Usb,4));std::cout<<"OK\n";
}
