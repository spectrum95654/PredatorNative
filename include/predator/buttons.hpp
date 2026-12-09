#pragma once
#include "predator/button_logic.hpp"
#include "predator/hid.hpp"
#include <memory>
namespace predator {
// One-shot wait; never changes a profile or launches any application.
bool wait_profile_button(DWORD timeout_ms);
// One owner, one calling thread. COM must be initialized before construction.
// Keeps COL06 open between events. No thread, timers, polling, or UI owned by this class.
class ProfileButtonListener {
 std::unique_ptr<HidCollection> hid_;
public:
 ProfileButtonListener();
 ~ProfileButtonListener();
 ProfileButtonListener(const ProfileButtonListener&)=delete;
 ProfileButtonListener& operator=(const ProfileButtonListener&)=delete;
 bool wait(DWORD timeout_ms,HANDLE stop=nullptr);
 ButtonResult wait_and_dispatch(DWORD timeout_ms,const ButtonCallbacks&);
};
// Call only for an actual, independently verified activation event supplied by the host.
// Raw Input decoder is provided by predator_keyboard; dispatch accepts the decoded event.
ButtonResult dispatch_predator_activation(const ButtonCallbacks&);
}
