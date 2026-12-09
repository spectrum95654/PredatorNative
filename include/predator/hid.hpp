#pragma once
#include "predator/protocol.hpp"
#include <windows.h>
#include <string>
namespace predator {
class HidCollection { HANDLE h_=INVALID_HANDLE_VALUE; public: explicit HidCollection(bool button=false);~HidCollection();HidCollection(const HidCollection&)=delete;HidCollection& operator=(const HidCollection&)=delete;Report exchange(Report tx);bool wait_profile_button(DWORD timeout_ms,HANDLE stop=nullptr);private:bool button_;};
}
