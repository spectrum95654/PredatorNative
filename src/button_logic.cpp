#include "predator/button_logic.hpp"
#include <stdexcept>
namespace predator {
ButtonResult dispatch_button(ButtonEvent event,const ButtonCallbacks& callbacks,const ProfileCycleAction& cycle){
 switch(event){
 case ButtonEvent::PredatorLaunch:
  if(!callbacks.open_application)return ButtonResult::NoHandler;
  callbacks.open_application();return ButtonResult::PredatorRequested;
 case ButtonEvent::ProfileCycle: {
  if(!cycle)return ButtonResult::NoHandler;
  auto result=cycle();if(!result)return ButtonResult::ProfileBlocked;
  if(next_ac_profile(result->before)!=result->after)throw std::logic_error("Unexpected confirmed profile transition");
  if(callbacks.profile_changed)callbacks.profile_changed(*result,profile_osd(result->after));
  return ButtonResult::ProfileChanged;
 }
 }
 return ButtonResult::NoHandler;
}
}
