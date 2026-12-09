#include "predator/button_logic.hpp"
#include <cstdlib>
#include <iostream>
using namespace predator;
void check(bool v){if(!v){std::cerr<<"FAIL\n";std::exit(1);}}
int main(){
 const Profile expected[]={Profile::Balanced,Profile::Performance,Profile::Turbo,Profile::Eco,Profile::Quiet,Profile::Balanced};
 const OsdState osds[]={OsdState::Performance,OsdState::Turbo,OsdState::Eco,OsdState::Quiet,OsdState::Balanced};
 for(unsigned i=0;i<5;++i)check(next_ac_profile(expected[i])==expected[i+1]);
 check(!next_ac_profile(static_cast<Profile>(255)));
 check(ac_cycle_allowed(1,1,50));check(ac_cycle_allowed(1,1,100));
 check(!ac_cycle_allowed(1,1,49));check(!ac_cycle_allowed(1,1,255));
 check(!ac_cycle_allowed(1,0,100));check(!ac_cycle_allowed(0,1,100));check(!ac_cycle_allowed(4,1,100));check(!ac_cycle_allowed(1,255,100));
 const uint8_t good[]={4,0x85,0xff},bad[]={4,0x85,0},extra[]={4,0x85,0xff,0};
 check(is_profile_button_report(good,3));check(!is_profile_button_report(good,2));check(!is_profile_button_report(extra,4));check(!is_profile_button_report(bad,3));check(!is_profile_button_report(nullptr,3));
 unsigned cycled=0,shown=0,launched=0;
 ButtonCallbacks callbacks;
 callbacks.profile_changed=[&](ProfileTransition t,OsdState o){check(t.before==expected[shown]);check(t.after==expected[shown+1]);check(o==osds[shown]);++shown;};
 callbacks.open_application=[&]{++launched;};
 ProfileCycleAction cycle=[&]()->std::optional<ProfileTransition>{auto i=cycled++;return ProfileTransition{expected[i],expected[i+1]};};
 for(unsigned i=0;i<5;++i)check(dispatch_button(ButtonEvent::ProfileCycle,callbacks,cycle)==ButtonResult::ProfileChanged);
 check(cycled==5&&shown==5&&launched==0);
 check(dispatch_button(ButtonEvent::PredatorLaunch,callbacks,cycle)==ButtonResult::PredatorRequested);
 check(cycled==5&&shown==5&&launched==1);
 check(dispatch_button(ButtonEvent::ProfileCycle,callbacks,[]()->std::optional<ProfileTransition>{return std::nullopt;})==ButtonResult::ProfileBlocked);
 check(shown==5&&launched==1);
 check(dispatch_button(ButtonEvent::PredatorLaunch,{},cycle)==ButtonResult::NoHandler);
 check(dispatch_button(ButtonEvent::ProfileCycle,callbacks,{})==ButtonResult::NoHandler);
 bool rejected=false;try{dispatch_button(ButtonEvent::ProfileCycle,callbacks,[]()->std::optional<ProfileTransition>{return ProfileTransition{Profile::Balanced,Profile::Turbo};});}catch(const std::logic_error&){rejected=true;}check(rejected);
 check(shown==5&&launched==1);
 std::cout<<"OK: five-step cycle, power guards, report, OSD routing, Predator callback isolation\n";
}
