#include "predator/activation.hpp"
#include <stdexcept>
namespace predator {
Activation::Activation(){request_=CreateEventW(nullptr,FALSE,FALSE,L"Local\\PredatorNative.PHN16-73.Activation.v1");if(!request_)throw std::runtime_error("Activation event failed");gate_=CreateMutexW(nullptr,FALSE,L"Local\\PredatorNative.PHN16-73.Instance.v1");auto e=GetLastError();if(!gate_){CloseHandle(request_);throw std::runtime_error("Instance gate failed");}primary_=e!=ERROR_ALREADY_EXISTS;}
Activation::~Activation(){if(gate_)CloseHandle(gate_);if(request_)CloseHandle(request_);}
void Activation::request()const{if(!SetEvent(request_))throw std::runtime_error("Activation request failed");}
bool restore_window(HWND h)noexcept{if(!IsWindow(h))return false;if(IsIconic(h))ShowWindow(h,SW_RESTORE);else ShowWindow(h,SW_SHOW);if(SetForegroundWindow(h)||GetForegroundWindow()==h)return true;
 // Explicit activation request: raise once without keeping the window topmost.
 const bool was_topmost=(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;
 if(!was_topmost){if(SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE))SetWindowPos(h,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);}
 if(SetForegroundWindow(h)||GetForegroundWindow()==h)return true;
 FLASHWINFO flash{sizeof(flash),h,FLASHW_TRAY,2,0};FlashWindowEx(&flash);return false;}
}
