#include "predator/buttons.hpp"
#include "predator/profiles.hpp"
#include "predator/platform.hpp"
namespace predator {
ProfileButtonListener::ProfileButtonListener(){require_supported_machine();hid_=std::make_unique<HidCollection>(true);}
ProfileButtonListener::~ProfileButtonListener()=default;
bool ProfileButtonListener::wait(DWORD timeout,HANDLE stop){return hid_->wait_profile_button(timeout,stop);}
}
