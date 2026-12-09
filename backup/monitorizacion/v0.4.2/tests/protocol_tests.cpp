#include "predator/protocol.hpp"
#include <cstdlib>
#include <iostream>
using namespace predator;
void check(bool v){if(!v){std::cerr<<"FAIL\n";std::exit(1);}}
int main(){auto r=profile_read();check(r[0]==0xa0&&r[1]==0&&r[2]==0xa0&&r[3]==1&&r[5]==2&&r[64]==0);for(unsigned i=0;i<5;++i){auto w=profile_write(static_cast<Profile>(i));check(w[5]==1&&w[6]==i);r[2]=0xe0;r[5]=static_cast<uint8_t>(i);check(parse_profile(r)==static_cast<Profile>(i));}r[5]=6;check(!parse_profile(r));check(!profile_allowed(Profile::Turbo,0,100));check(!profile_allowed(Profile::Turbo,1,49));check(profile_allowed(Profile::Turbo,1,50));check(profile_allowed(Profile::Eco,0,30));check(profile_allowed(Profile::Eco,1,100));check(profile_allowed(Profile::Eco,1,49));check(sensor_value(0x071b00,false)==1819);check(sensor_value(0x2e00,true)==46);check(!sensor_value(0,true));check(sensor_value(0,false)==0);check(!sensor_value(1,false));auto e=parse_engine(L"pid_10984_luid_0x00000000_0x00012FA2_phys_0_eng_10_engtype_");check(e&&e->low==0x12fa2&&e->engine==10&&e->kind==L"SinTipo");check(!parse_engine(L"bad"));check(luid_name(0,0x135ef)==L"luid_0x00000000_0x000135ef");std::cout<<"OK\n";}
