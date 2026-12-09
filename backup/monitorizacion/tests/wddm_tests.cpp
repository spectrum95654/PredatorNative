#include "historical_wddm.hpp"
#include <cstdlib>
#include <iostream>
using namespace predator;
void check(bool v){if(!v){std::cerr<<"FAIL\n";std::exit(1);}}
int main(){auto e=parse_engine(L"pid_10984_luid_0x00000000_0x00012FA2_phys_0_eng_10_engtype_");check(e&&e->low==0x12fa2&&e->engine==10&&e->kind==L"SinTipo");check(!parse_engine(L"bad"));check(luid_name(0,0x135ef)==L"luid_0x00000000_0x000135ef");std::cout<<"OK\n";}
