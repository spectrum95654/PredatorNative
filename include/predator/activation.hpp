#pragma once
#include <windows.h>
namespace predator {
// Explicit local-session IPC. Does NOT detect the hardware Predator key.
// Host owns lifetime and can wait on handle with other events; no thread here.
class Activation {
 HANDLE gate_=nullptr,request_=nullptr;bool primary_=false;
public:
 Activation();~Activation();Activation(const Activation&)=delete;Activation& operator=(const Activation&)=delete;
 bool primary()const noexcept{return primary_;}
 HANDLE wait_handle()const noexcept{return primary_?request_:nullptr;}
 void request()const;
};
// Restore caller-owned HWND. Windows can deny foreground activation; returns actual result.
bool restore_window(HWND) noexcept;
}
