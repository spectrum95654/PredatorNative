#pragma once
// Windows adapter for the thermal model. The production gate is intentionally
// closed until the physical AUTO/EC acceptance tests pass. No worker starts when off.
#include <windows.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include "thermal_model.hpp"
#include "preferences_store.hpp"
#include "../common/ipc_names.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include "predator/profiles.hpp"
#include "predator/power_protocol.hpp"
#include "predator/config_protocol.hpp"
namespace thermal_runtime {
inline constexpr auto& stop_name=predator_ipc::thermal_stop;
inline constexpr wchar_t window_name[]=L"PredatorNative.Thermal.Worker";
struct Handle {HANDLE h{};~Handle(){if(h)CloseHandle(h);}Handle()=default;Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;};
inline void notify(WPARAM status=0) noexcept{if(auto h=FindWindowW(predator_ipc::gui_window,nullptr))PostMessageW(h,predator_ipc::thermal_state_message,status,0);}
inline bool stop() noexcept{Handle event;event.h=OpenEventW(EVENT_MODIFY_STATE,FALSE,stop_name);return event.h&&SetEvent(event.h);}
inline bool launch(){if(!thermal_model::hardware_validated)return false;std::wstring exe(32768,L'\0');auto n=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));if(!n||n>=exe.size())return false;exe.resize(n);auto cmd=L"\""+exe+L"\" --thermal";STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return false;CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;}
// Only the two temperature GETs are performed during regular samples. The WMI
// instance is owned by this thread. Mode/speed verification is restricted to entry
// and confirmed AUTO on exit. Accepted SET values are not a claim about RPM.
class Controller {
 std::unique_ptr<predator::Wmi> w;
 thermal_model::Control cpu,gpu;
 std::optional<unsigned> sent_cpu,sent_gpu;
 bool modified=false,entered=false;
 uint64_t call(const wchar_t* m,uint64_t v,bool write=false){return w->acer_call(L"AcerGamingFunction",m,v,write);}
 unsigned behavior(){return static_cast<unsigned>(call(L"GetGamingFanBehavior",9)>>8);}
 void write(predator::ManualFan channel,unsigned v,std::optional<unsigned>& sent){if(sent&&*sent==v)return;predator::require_ac50();modified=true;call(L"SetGamingFanSpeed",predator::fan_speed_command(channel,v),true);sent=v;}
public:
 explicit Controller(const thermal_model::Profile& p):cpu{thermal_model::compile(p.cpu,p.quant),p.hysteresis},gpu{thermal_model::compile(p.gpu,p.quant),p.hysteresis}{if(!thermal_model::valid(p))throw std::invalid_argument("Thermal profile");}
 void sample(){
  predator::OperationLock lock;predator::require_ac50();
  if(!w){auto p=predator::profile_status();if(predator::confirmed_power_source(p.hid_ac,p.windows_ac)!=predator::PowerSource::ConventionalAc)throw std::runtime_error("Original AC required");w=std::make_unique<predator::Wmi>(L"ROOT\\WMI");if(behavior()!=0x41)throw std::runtime_error("Start from AUTO");}
  auto a=predator::sensor_value(call(L"GetGamingSysInfo",0x101),true),b=predator::sensor_value(call(L"GetGamingSysInfo",0xa01),true);
  // Sleeping/invalid GPU cannot be distinguished reliably here; exit safely.
  if(!a||!b||!*a||!*b||*a>=80||*b>=80)throw std::runtime_error("Thermal sensor guard");
  auto c=cpu.sample(*a),g=gpu.sample(*b);
  write(predator::ManualFan::Cpu,c,sent_cpu);write(predator::ManualFan::Gpu,g,sent_gpu);
  if(!entered){predator::require_ac50();modified=true;call(L"SetGamingFanBehavior",predator::fan_manual_command(predator::ManualFan::Both),true);Sleep(1000);predator::require_ac50();if(behavior()!=0xc3||(call(L"GetGamingFanSpeed",1)>>8)!=c||(call(L"GetGamingFanSpeed",4)>>8)!=g)throw std::runtime_error("Manual entry not confirmed");entered=true;}
 }
 bool recover() noexcept{if(!modified)return true;sent_cpu.reset();sent_gpu.reset();try{predator::OperationLock lock;predator::require_ac50();w=std::make_unique<predator::Wmi>(L"ROOT\\WMI");call(L"SetGamingFanBehavior",0x410009,true);if(behavior()!=0x41)return false;modified=entered=false;return true;}catch(...){return false;}}
};
struct Receiver {HANDLE event{};bool retry=false;};
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));auto r=reinterpret_cast<Receiver*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(r){if(m==WM_POWERBROADCAST&&(w==PBT_APMSUSPEND||w==PBT_APMPOWERSTATUSCHANGE)){if(w==PBT_APMSUSPEND){SetEvent(r->event);}else if(r->retry){SetEvent(r->event);}else try{predator::require_ac50();}catch(...){SetEvent(r->event);}return TRUE;}if(m==WM_QUERYENDSESSION){SetEvent(r->event);return TRUE;}if(m==WM_ENDSESSION&&w){SetEvent(r->event);return 0;}if(m==WM_CLOSE){SetEvent(r->event);return 0;}}return DefWindowProcW(h,m,w,l);}
inline int run(HINSTANCE inst){
 if(!thermal_model::hardware_validated){notify(2);return 2;}
 Handle event,gate;HWND hwnd=nullptr;int result=2;
 try{
  // Presence gate is created while holding the same mutex used by cooling workers.
  {predator::OperationLock lock;gate.h=CreateMutexW(nullptr,FALSE,predator_ipc::thermal_gate);if(!gate.h||GetLastError()==ERROR_ALREADY_EXISTS)throw std::runtime_error("Thermal gate unavailable");event.h=CreateEventW(nullptr,TRUE,FALSE,stop_name);if(!event.h)throw std::runtime_error("Thermal stop event");ResetEvent(event.h);}
  auto settings=preferences_store::load().thermal;auto p=settings.slots[settings.selected];predator::ComSession com;Controller control(p);Receiver receiver{event.h};WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=window_name;if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Thermal window class");hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,window_name,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,inst,&receiver);if(!hwnd)throw std::runtime_error("Thermal window");notify();
  bool failed=false;try{for(;;){if(WaitForSingleObject(event.h,0)==WAIT_OBJECT_0)break;control.sample();const auto deadline=GetTickCount64()+static_cast<ULONGLONG>(p.seconds)*1000;bool stop_now=false;for(;;){auto now=GetTickCount64();if(now>=deadline)break;auto r=MsgWaitForMultipleObjectsEx(1,&event.h,static_cast<DWORD>(deadline-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);if(r==WAIT_OBJECT_0){stop_now=true;break;}if(r==WAIT_TIMEOUT)break;if(r!=WAIT_OBJECT_0+1){stop_now=true;break;}MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){stop_now=true;break;}TranslateMessage(&m);DispatchMessageW(&m);}if(stop_now)break;}if(stop_now)break;}}catch(...){failed=true;}
  // Do not declare success or release exclusivity until AUTO is confirmed. On
  // failure, keep a sleeping worker awaiting explicit OFF retry or a power event.
  for(;;){ResetEvent(event.h);if(control.recover()){result=failed?2:0;break;}receiver.retry=true;notify(3);auto r=MsgWaitForMultipleObjectsEx(1,&event.h,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);while(r==WAIT_OBJECT_0+1){MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT)SetEvent(event.h);else{TranslateMessage(&m);DispatchMessageW(&m);}}r=MsgWaitForMultipleObjectsEx(1,&event.h,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);}if(r!=WAIT_OBJECT_0)break;}
  DestroyWindow(hwnd);hwnd=nullptr;
 }catch(...){if(hwnd)DestroyWindow(hwnd);}
 if(gate.h){CloseHandle(gate.h);gate.h=nullptr;}notify(result?2:0);return result;
}
}
