#pragma once
#include "predator/controller.hpp"
#include <windows.h>
#include <memory>
namespace predator {
struct RuntimeOptions {
 bool profile_button=false; // opt-in: physical press writes an allowed profile for recognized power source
 bool raw_keyboard=true,microphone=true,touchpad=true,session=true;
};
// Host supplies an existing HWND, COM session and message pump. No GUI or service created.
// Must be destroyed on its owner thread before the HWND. WM_APP range is reserved for this runtime.
class Runtime {
 struct Impl;std::unique_ptr<Impl> impl_;
public:
 Runtime(HWND receiver,UINT message_base,ControllerCallbacks callbacks,Preferences preferences={},RuntimeOptions options={},std::function<void(const char*)> error={});
 ~Runtime();Runtime(const Runtime&)=delete;Runtime& operator=(const Runtime&)=delete;
 bool process(UINT message,WPARAM w,LPARAM l);
 void preferences(Preferences p);
};
}
