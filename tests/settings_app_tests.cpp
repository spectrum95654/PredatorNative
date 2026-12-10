#include "settings_model.hpp"
#include <stdexcept>
#include <iostream>
using namespace predator;
using namespace predator::settings;
void check(bool ok){if(!ok)throw std::runtime_error("settings test failed");}
template<class F> void reject(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("invalid setting accepted");}
int main(){
 for(int i=0;i<3;++i){auto m=mux_mode(i);check(mux_index(m)==i);check(mux_command(m)==static_cast<unsigned>((i+1)*256+2));}
 for(int i=0;i<4;++i){auto u=usb_mode(i);check(usb_index(u)==i);check(usb_index(decode_usb(usb_command(u)&~255ULL))==i);}
 check(!usb_mode(0).enabled&&usb_mode(0).cutoff==30);check(usb_index({false,10})==0);check(usb_index({false,20})==0);
 reject([]{mux_mode(-1);});reject([]{mux_mode(3);});reject([]{usb_mode(4);});reject([]{usb_index({true,0});});
 for(auto f:{Field::Mux,Field::Battery,Field::Usb,Field::Overdrive}){check(can_apply(f,0,1,false,true));check(!can_apply(f,0,0,false,true));check(!can_apply(f,std::nullopt,1,false,true));check(!can_apply(f,0,1,true,true));check(!can_apply(f,0,1,false,false));check(!can_apply(f,0,-1,false,true));check(!can_apply(f,99,1,false,true));}
 check(!valid(Field::Battery,2));check(!valid(Field::Overdrive,2));check(!valid(Field::Mux,3));check(!valid(Field::Usb,4));std::cout<<"OK\n";
}
