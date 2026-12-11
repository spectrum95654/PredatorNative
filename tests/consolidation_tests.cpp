#include "predator/profile_cycle.hpp"
#include <stdexcept>
#include <set>
#include <iostream>
using namespace predator;
void check(bool b){if(!b)throw std::runtime_error("consolidation test");}
int main(){
 for(unsigned i=0;i<5;++i){auto p=static_cast<Profile>(i);check(profile_available(p,1,1));check(profile_available(p,0,0)==(i==2||i==4));check(profile_available(p,4,1)==(i==2||i==4));check(!profile_available(p,0,1));check(!profile_available(p,4,0));check(!profile_available(p,255,1));check(!profile_available(p,1,255));check(next_available_profile(p,1,1,100)==next_ac_profile(p));}
 for(auto raw:{0,4}){uint8_t ac=raw==4?1:0;check(next_available_profile(Profile::Eco,raw,ac,100)==Profile::Balanced);check(next_available_profile(Profile::Balanced,raw,ac,100)==Profile::Eco);check(!next_available_profile(Profile::Balanced,raw,ac,29));check(next_available_profile(Profile::Turbo,raw,ac,29)==Profile::Balanced);check(!profile_write_allowed(Profile::Quiet,raw,ac,100));}
 check(next_available_profile(Profile::Performance,1,1,49)==Profile::Eco);check(!next_available_profile(Profile::Eco,0,1,100));check(!next_available_profile(static_cast<Profile>(255),1,1,100));
 std::cout<<"OK: source policy, cyclic skip, guards\n";
}
