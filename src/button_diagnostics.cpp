#include "predator/buttons.hpp"
#include "predator/profiles.hpp"
namespace predator {
// This historical diagnostic dispatcher expects the full five-profile AC cycle.
// The production resident uses wait() plus cycle_profile(mask), independently.
ButtonResult ProfileButtonListener::wait_and_dispatch(DWORD timeout,const ButtonCallbacks& callbacks){
 if(!wait(timeout))return ButtonResult::Timeout;
 return dispatch_button(ButtonEvent::ProfileCycle,callbacks,[](){return cycle_profile_on_ac();});
}
bool wait_profile_button(DWORD timeout){ProfileButtonListener listener;return listener.wait(timeout);}
ButtonResult dispatch_predator_activation(const ButtonCallbacks& callbacks){return dispatch_button(ButtonEvent::PredatorLaunch,callbacks,{});}
}
