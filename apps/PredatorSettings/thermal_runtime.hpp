#pragma once
// Thermal worker: no hardware access while OFF. The existing Hotkeys host
// watches the process handle (not a poll) and attempts AUTO after an abnormal exit.
#include <windows.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include "thermal_model.hpp"
#include "preferences_store.hpp"
#include "../common/ipc_names.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include "predator/config_protocol.hpp"
namespace thermal_runtime {
inline constexpr auto& stop_name=predator_ipc::thermal_stop;
inline constexpr wchar_t window_name[]=L"PredatorNative.Thermal.Worker";
struct Handle {
 HANDLE h{};~Handle(){reset();}Handle()=default;Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
 void reset(HANDLE next=nullptr) noexcept{if(h)CloseHandle(h);h=next;}
};
inline void notify(WPARAM status=0) noexcept{if(auto h=FindWindowW(predator_ipc::gui_window,nullptr))PostMessageW(h,predator_ipc::thermal_state_message,status,0);if(auto h=FindWindowW(predator_ipc::hotkeys_window,nullptr))PostMessageW(h,predator_ipc::thermal_alert_message,status,0);}
inline bool stop() noexcept{Handle event;event.h=OpenEventW(EVENT_MODIFY_STATE,FALSE,stop_name);return event.h&&SetEvent(event.h);}
inline bool launch(){if(!FindWindowW(predator_ipc::hotkeys_window,nullptr))return false;std::wstring exe(32768,L'\0');auto n=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));if(!n||n>=exe.size())return false;exe.resize(n);auto cmd=L"\""+exe+L"\" --thermal";STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return false;CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;}
inline uint64_t call(predator::Wmi& w,const wchar_t* m,uint64_t v,bool write=false){return w.acer_call(L"AcerGamingFunction",m,v,write);}
// Recovery is deliberately independent of power, profile, temperature and cache.
inline bool restore_auto(predator::Wmi& w){call(w,L"SetGamingFanBehavior",0x410009,true);Sleep(1000);return (call(w,L"GetGamingFanBehavior",9)>>8)==0x41;}
inline bool emergency_auto() noexcept{try{predator::OperationLock lock;predator::Wmi w(L"ROOT\\WMI");return restore_auto(w);}catch(...){return false;}}
class Controller {
 std::unique_ptr<predator::Wmi> w;
 thermal_model::Control cpu,gpu;
 std::optional<unsigned> sent_cpu,sent_gpu;
 uint64_t last_sample=0,next_curve=0,interval;
 bool modified=false,entered=false;
 unsigned behavior(){return static_cast<unsigned>(call(*w,L"GetGamingFanBehavior",9)>>8);}
 void write(predator::ManualFan channel,unsigned v,std::optional<unsigned>& sent){if(sent&&*sent==v)return;modified=true;call(*w,L"SetGamingFanSpeed",predator::fan_speed_command(channel,v),true);sent=v;}
 void check_live(HANDLE stop_event,HANDLE host,uint64_t stamp){if(WaitForSingleObject(stop_event,0)!=WAIT_TIMEOUT||WaitForSingleObject(host,0)!=WAIT_TIMEOUT||!thermal_model::fresh(GetTickCount64(),stamp))throw std::runtime_error("Thermal stop or stale sample");}
public:
 explicit Controller(const thermal_model::Profile& p):cpu{thermal_model::compile(p.cpu,p.quant),p.hysteresis},gpu{thermal_model::compile(p.gpu,p.quant),p.hysteresis},interval(static_cast<uint64_t>(p.seconds)*1000){if(!thermal_model::valid(p))throw std::invalid_argument("Thermal profile");}
 void sample(HANDLE stop_event,HANDLE host){
  const auto start=GetTickCount64();
  if(last_sample&&!thermal_model::fresh(start,last_sample))throw std::runtime_error("Thermal sampling delayed");
  predator::OperationLock lock;
  check_live(stop_event,host,start);
  if(!w){w=std::make_unique<predator::Wmi>(L"ROOT\\WMI");if(behavior()!=0x41)throw std::runtime_error("Start from AUTO");}
  const auto stamp=GetTickCount64();check_live(stop_event,host,start);if(last_sample&&!thermal_model::fresh(stamp,last_sample))throw std::runtime_error("Thermal sampling delayed");
  auto a=predator::sensor_value(call(*w,L"GetGamingSysInfo",0x101),true);
  const auto limit=entered?thermal_model::stop_limit_c:thermal_model::start_limit_c;
  if(!a||!thermal_model::valid_temperature(*a,limit))throw std::runtime_error("CPU thermal guard");
  check_live(stop_event,host,stamp);
  auto b=predator::sensor_value(call(*w,L"GetGamingSysInfo",0xa01),true);
  if(!b||!thermal_model::valid_temperature(*b,limit))throw std::runtime_error("GPU thermal guard");
  check_live(stop_event,host,stamp);
  const auto now=GetTickCount64();const bool due=!entered||now>=next_curve;
  if(sent_cpu)cpu.last=*sent_cpu;if(sent_gpu)gpu.last=*sent_gpu;
  auto c=cpu.sample(*a),g=gpu.sample(*b);
  const bool change_cpu=!sent_cpu||thermal_model::write_due(c,*sent_cpu,due);
  const bool change_gpu=!sent_gpu||thermal_model::write_due(g,*sent_gpu,due);
  // Do not query mode in idle samples. Before any changed write, respect a
  // firmware/external mode change; never re-enter custom mode automatically.
  if(entered&&(change_cpu||change_gpu)){const auto mode=behavior();if(mode!=0xc3){if(mode==0x41){modified=false;entered=false;}throw std::runtime_error("Firmware changed fan mode");}}
  if(change_cpu){check_live(stop_event,host,stamp);write(predator::ManualFan::Cpu,c,sent_cpu);}
  if(change_gpu){check_live(stop_event,host,stamp);write(predator::ManualFan::Gpu,g,sent_gpu);}
  if(!entered){check_live(stop_event,host,stamp);modified=true;call(*w,L"SetGamingFanBehavior",predator::fan_manual_command(predator::ManualFan::Both),true);if(WaitForSingleObject(stop_event,1000)!=WAIT_TIMEOUT)throw std::runtime_error("Thermal stop");if(behavior()!=0xc3||(call(*w,L"GetGamingFanSpeed",1)>>8)!=c||(call(*w,L"GetGamingFanSpeed",4)>>8)!=g)throw std::runtime_error("Manual entry not confirmed");entered=true;}
  check_live(stop_event,host,stamp);last_sample=stamp;if(due)next_curve=now+interval;
 }
 bool recover() noexcept{
  if(!modified)return true;sent_cpu.reset();sent_gpu.reset();
  try{predator::OperationLock lock;w=std::make_unique<predator::Wmi>(L"ROOT\\WMI");if(!restore_auto(*w))return false;modified=entered=false;return true;}catch(...){return false;}
 }
};
struct Receiver {HANDLE event{};Controller* control{};};
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
 auto r=reinterpret_cast<Receiver*>(GetWindowLongPtrW(h,GWLP_USERDATA));
 if(r){
  if(m==WM_POWERBROADCAST&&(w==PBT_APMSUSPEND||w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND)){SetEvent(r->event);if(r->control)r->control->recover();return TRUE;}
  if(m==WM_QUERYENDSESSION){SetEvent(r->event);if(r->control)r->control->recover();return TRUE;}
  if(m==WM_ENDSESSION&&w){SetEvent(r->event);if(r->control)r->control->recover();return 0;}
  if(m==WM_CLOSE){SetEvent(r->event);return 0;}
 }
 return DefWindowProcW(h,m,w,l);
}
inline bool wait_until(HANDLE stop_event,HANDLE host,uint64_t deadline,bool watch_host){
 HANDLE handles[]={stop_event,host};const DWORD count=watch_host?2u:1u;
 for(;;){MSG queued{};while(PeekMessageW(&queued,nullptr,0,0,PM_REMOVE)){if(queued.message==WM_QUIT)return false;TranslateMessage(&queued);DispatchMessageW(&queued);}const auto now=GetTickCount64();if(now>=deadline)return true;
  auto r=MsgWaitForMultipleObjectsEx(count,handles,static_cast<DWORD>(deadline-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  if(r==WAIT_TIMEOUT)return true;if(r!=WAIT_OBJECT_0+count)return false;
  MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT)return false;TranslateMessage(&m);DispatchMessageW(&m);}
 }
}
inline int run(HINSTANCE inst){
 Handle event,gate,clean,host;HWND hwnd=nullptr;int result=2;bool armed=false;
 try{
  // Creation and the cooling check use the same hardware transaction mutex.
  {predator::OperationLock lock;gate.h=CreateMutexW(nullptr,FALSE,predator_ipc::thermal_gate);if(!gate.h||GetLastError()==ERROR_ALREADY_EXISTS)throw std::runtime_error("Thermal gate unavailable");event.h=CreateEventW(nullptr,TRUE,FALSE,stop_name);clean.h=CreateEventW(nullptr,TRUE,FALSE,predator_ipc::thermal_clean);if(!event.h||!clean.h)throw std::runtime_error("Thermal events");ResetEvent(event.h);ResetEvent(clean.h);}
  auto settings=preferences_store::load().thermal;auto p=settings.slots[settings.selected];predator::ComSession com;Controller control(p);Receiver receiver{event.h,&control};WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=window_name;if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Thermal window class");hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,window_name,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,inst,&receiver);if(!hwnd)throw std::runtime_error("Thermal window");
  // No manual writes until the existing resident acknowledges the crash watch.
  auto host_window=FindWindowW(predator_ipc::hotkeys_window,nullptr);DWORD host_pid=0;GetWindowThreadProcessId(host_window,&host_pid);if(!host_pid)throw std::runtime_error("Hotkeys required");host.h=OpenProcess(SYNCHRONIZE,FALSE,host_pid);DWORD_PTR ack=0;
  if(!host.h||!SendMessageTimeoutW(host_window,predator_ipc::thermal_watch_message,GetCurrentProcessId(),reinterpret_cast<LPARAM>(hwnd),SMTO_ABORTIFHUNG|SMTO_BLOCK,3000,&ack)||ack!=1)throw std::runtime_error("Thermal crash watch unavailable");
  armed=true;bool failed=false,announced=false;
  try{for(;;){if(WaitForSingleObject(event.h,0)!=WAIT_TIMEOUT||WaitForSingleObject(host.h,0)!=WAIT_TIMEOUT)break;const auto deadline=GetTickCount64()+thermal_model::safety_period_ms;control.sample(event.h,host.h);if(!announced){notify();announced=true;}if(!wait_until(event.h,host.h,deadline,true))break;}}catch(...){failed=true;}
  // Retry only during a fault, without restarting the custom mode. OFF and power
  // notifications can expedite retries. Keep the gate until confirmed AUTO.
  for(;;){ResetEvent(event.h);if(control.recover()){SetEvent(clean.h);result=failed?2:0;break;}notify(3);wait_until(event.h,nullptr,GetTickCount64()+3000,false);}
  receiver.control=nullptr;DestroyWindow(hwnd);hwnd=nullptr;
 }catch(...){if(hwnd){SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);DestroyWindow(hwnd);}if(clean.h&&!armed)SetEvent(clean.h);}
 gate.reset();notify(result?2:0);return result;
}
}
