#include "predator/buttons.hpp"
#include "predator/profiles.hpp"
#include "predator/platform.hpp"
namespace predator {
ProfileButtonListener::ProfileButtonListener(){require_supported_machine();hid_=std::make_unique<HidCollection>(true);}
ProfileButtonListener::~ProfileButtonListener()=default;
bool ProfileButtonListener::wait(DWORD timeout,HANDLE stop){return hid_->wait_profile_button(timeout,stop);}
ButtonResult ProfileButtonListener::wait_and_dispatch(DWORD timeout,const ButtonCallbacks& callbacks){
 if(!wait(timeout))return ButtonResult::Timeout;
 return dispatch_button(ButtonEvent::ProfileCycle,callbacks,cycle_profile);
}
bool wait_profile_button(DWORD timeout){ProfileButtonListener listener;return listener.wait(timeout);}
ButtonResult dispatch_predator_activation(const ButtonCallbacks& callbacks){return dispatch_button(ButtonEvent::PredatorLaunch,callbacks,{});}
}
