#include "../common/ipc_names.hpp"
#include "preferences_store.hpp"
#include "thermal_runtime.hpp"
#include "predator_version.hpp"
#include "hotkeys_host.hpp"
#include "predator/runtime.hpp"
#include "predator/wmi.hpp"
#include "predator/activation.hpp"
#include "predator/osd_protocol.hpp"
#include "predator/profiles.hpp"
#include "predator/platform.hpp"
#include "dark_ui.hpp"
#include <shellapi.h>
#include <thread>
#include <array>
#include <sstream>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace hotkeys_host { namespace {
constexpr auto& gate_name=predator_ipc::hotkeys_gate;
constexpr auto& stop_name=predator_ipc::hotkeys_stop;
constexpr auto& receiver_class=predator_ipc::hotkeys_window;
constexpr wchar_t osd_class[]=L"PredatorSettings.Hotkeys.Indicator";
constexpr UINT tray_message=WM_APP+205,reload_message=WM_APP+206,show_profile_message=WM_APP+207;
constexpr UINT tray_id=1;
constexpr UINT_PTR resume_rgb_timer=8, auto_profile_timer=9;
// Match the logon task's 10-second hardware settling time.
constexpr UINT resume_rgb_delay_ms=10000,unlock_rgb_delay_ms=3000;
constexpr GUID acdc_source={0x5d3e9a59,0xe9D5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};
constexpr GUID battery_percent={0xa7ad8041,0xb45a,0x4cae,{0x87,0xa3,0xee,0xcb,0xb4,0x68,0xa9,0xe1}};
void gui_notify(UINT message,WPARAM w=0) noexcept {if(auto h=FindWindowW(predator_ipc::gui_window,nullptr))PostMessageW(h,message,w,0);}
HICON tray_icon(){return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetricsForDpi(SM_CXSMICON,GetDpiForSystem()),GetSystemMetricsForDpi(SM_CYSMICON,GetDpiForSystem()),0));}
HBITMAP menu_icon(int i){BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=16;bi.bmiHeader.biHeight=-16;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;void* pixels{};auto dc=CreateCompatibleDC(nullptr);if(!dc)return nullptr;auto bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);if(!bm){DeleteDC(dc);return nullptr;}auto old=SelectObject(dc,bm);dark_ui::fill(dc,{0,0,16,16},RGB(255,255,255));dark_ui::profile_icon(dc,8,8,14,i,RGB(0,0,0));GdiFlush();auto* data=static_cast<DWORD*>(pixels);const auto c=GetSysColor(COLOR_MENUTEXT);for(int p=0;p<256;++p){unsigned a=255-(data[p]&255);data[p]=(a<<24)|((GetRValue(c)*a/255)<<16)|((GetGValue(c)*a/255)<<8)|(GetBValue(c)*a/255);}SelectObject(dc,old);DeleteDC(dc);return bm;}

struct Handle {HANDLE h=nullptr;~Handle(){if(h)CloseHandle(h);} };
std::filesystem::path executable(){std::wstring p(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,p.data(),static_cast<DWORD>(p.size()));if(!n||n>=p.size())throw std::runtime_error("Executable path");p.resize(n);return p;}
bool launch(const wchar_t* args){auto exe=executable();std::wstring cmd=L"\""+exe.wstring()+L"\"";if(*args){cmd+=L" ";cmd+=args;}STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,*args?0:CREATE_SUSPENDED,nullptr,nullptr,&si,&pi))return false;if(!*args){AllowSetForegroundWindow(pi.dwProcessId);if(ResumeThread(pi.hThread)==static_cast<DWORD>(-1)){TerminateProcess(pi.hProcess,2);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return false;}}CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;}
constexpr const wchar_t* labels[]={L"Turbo",L"Rendimiento",L"Equilibrado",L"Silencioso",L"Eco",L"Mayúsculas activadas",L"Mayúsculas desactivadas",L"Bloqueo numérico activado",L"Bloqueo numérico desactivado",L"Micrófono silenciado",L"Micrófono activo",L"Panel táctil desactivado",L"Panel táctil activado"};
LRESULT CALLBACK osd_proc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){case WM_NCDESTROY:if(auto owner=static_cast<HWND*>(GetPropW(h,L"PredatorNative.IndicatorOwner"))){*owner=nullptr;RemovePropW(h,L"PredatorNative.IndicatorOwner");}break;case WM_TIMER:if(w==1){KillTimer(h,1);DestroyWindow(h);return 0;}break;case WM_MOUSEACTIVATE:return MA_NOACTIVATE;case WM_NCHITTEST:return HTTRANSPARENT;case WM_ERASEBKGND:return 1;case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);SetDCBrushColor(dc,RGB(30,30,30));FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));const int dpi=GetDpiForWindow(h),sz=MulDiv(92,dpi,96),cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;auto state=static_cast<int>(GetWindowLongPtrW(h,GWLP_USERDATA));
 dark_ui::osd_icon(dc,cx,cy,sz,state,RGB(255,255,255),RGB(30,30,30));
 EndPaint(h,&ps);return 0;}}
 return DefWindowProcW(h,m,w,l);}
struct Host {
 std::unique_ptr<predator::Runtime> runtime;HWND indicator{};
 hotkeys_model::Preferences prefs{};HWND window{};HICON icon{};bool icon_added=false,version4=false;UINT taskbar_created=RegisterWindowMessageW(L"TaskbarCreated");std::thread direct;bool closing=false,menu_query=false,auto_query=false,auto_pending=false,suspended=false,resume_rgb_pending=false,resume_rgb_armed=false,resume_seen=false,session_locked=false;ULONGLONG resume_rgb_due=0;HPOWERNOTIFY source_notify{},percent_notify{};unsigned direct_result=255;std::optional<predator::ProfileStatus> menu_status;POINT menu_point{};
 thermal_runtime::Handle thermal_process,thermal_gate,thermal_clean,thermal_stop_event;
 bool thermal_warned=false;
 bool watch_thermal(DWORD pid,HWND worker){
  if(closing||thermal_process.h||thermal_gate.h||!pid||!worker)return false;
  DWORD actual=0;GetWindowThreadProcessId(worker,&actual);wchar_t cls[64]{};
  if(actual!=pid||!GetClassNameW(worker,cls,64)||lstrcmpW(cls,thermal_runtime::window_name)!=0)return false;
  thermal_process.h=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
  thermal_gate.h=OpenMutexW(SYNCHRONIZE,FALSE,predator_ipc::thermal_gate);
  thermal_clean.h=OpenEventW(SYNCHRONIZE,FALSE,predator_ipc::thermal_clean);
  thermal_stop_event.h=OpenEventW(EVENT_MODIFY_STATE,FALSE,predator_ipc::thermal_stop);
  if(thermal_process.h&&thermal_gate.h&&thermal_clean.h&&thermal_stop_event.h)return true;
  release_thermal();return false;
 }
 void thermal_alert(WPARAM status){
  if(status!=3){thermal_warned=false;return;}
  if(thermal_warned||!icon_added)return;thermal_warned=true;
  auto n=tray_data();n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_ERROR;lstrcpynW(n.szInfoTitle,L"PredatorNative",64);lstrcpynW(n.szInfo,L"AUTO no confirmado. Restablece Automático.",256);Shell_NotifyIconW(NIM_MODIFY,&n);
 }
 void release_thermal(){thermal_process.reset();thermal_clean.reset();thermal_stop_event.reset();thermal_gate.reset();}
 void thermal_finished(){
  DWORD exit_code=2;GetExitCodeProcess(thermal_process.h,&exit_code);
  const bool clean=WaitForSingleObject(thermal_clean.h,0)==WAIT_OBJECT_0;
  if(clean){release_thermal();thermal_runtime::notify(exit_code==0?0:exit_code==3?3:2);return;}
  const bool ok=thermal_runtime::emergency_auto();release_thermal();thermal_runtime::notify(ok?2:3);
 }

 ~Host(){if(direct.joinable())direct.join();remove_icon();if(icon)DestroyIcon(icon);hide();}
 NOTIFYICONDATAW tray_data(){NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=window;n.uID=tray_id;n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_SHOWTIP;n.uCallbackMessage=tray_message;n.hIcon=icon;lstrcpynW(n.szTip,L"PredatorNative",static_cast<int>(sizeof(n.szTip)/sizeof(wchar_t)));return n;}
 void remove_icon(){if(icon_added){auto n=tray_data();Shell_NotifyIconW(NIM_DELETE,&n);icon_added=false;}}
 void sync_icon(){if(icon_added)return;if(!icon)icon=tray_icon();if(!icon)return;auto n=tray_data();icon_added=Shell_NotifyIconW(NIM_ADD,&n)!=FALSE;if(icon_added){n.uVersion=NOTIFYICON_VERSION_4;version4=Shell_NotifyIconW(NIM_SETVERSION,&n)!=FALSE;}}
 void schedule_auto(UINT delay=750){if(!closing&&!suspended){auto_pending=true;SetTimer(window,auto_profile_timer,delay,nullptr);}}
 void automatic(){KillTimer(window,auto_profile_timer);if(closing||suspended||!auto_pending||direct.joinable())return;auto_pending=false;auto_query=true;menu_query=false;direct_result=254;const auto threshold=prefs.eco_threshold;try{direct=std::thread([this,threshold]{try{auto change=predator::apply_automatic_profile(threshold);if(change)direct_result=static_cast<unsigned>(change->after);}catch(...){direct_result=255;}});}catch(...){auto_query=false;}}
 void reload(){const auto old=prefs.eco_threshold;prefs=load();if(runtime)runtime->profile_mask(prefs.profiles);sync_icon();if(old!=prefs.eco_threshold)schedule_auto();}
 void activate(){open_settings();}
 void cancel_resume_rgb() noexcept{KillTimer(window,resume_rgb_timer);resume_rgb_pending=false;resume_rgb_armed=false;resume_rgb_due=0;}
 void arm_resume_rgb(UINT delay=resume_rgb_delay_ms) noexcept{if(!closing&&!session_locked&&resume_rgb_pending&&!resume_rgb_armed){resume_rgb_armed=SetTimer(window,resume_rgb_timer,delay,nullptr)!=0;resume_rgb_due=resume_rgb_armed?GetTickCount64()+delay:0;}}
 // Resume without a locked session uses the existing settling delay. When locked,
 // the unlock event is authoritative; cancel stale timers and coalesce events.
 void power_event(WPARAM w,LPARAM l){
  if(w==PBT_APMSUSPEND){suspended=true;auto_pending=false;KillTimer(window,auto_profile_timer);cancel_resume_rgb();resume_seen=false;return;}
  if((w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND)&&!resume_seen){
   suspended=false;resume_seen=true;resume_rgb_pending=true;arm_resume_rgb();schedule_auto(3000);return;
  }
  bool changed=w==PBT_APMPOWERSTATUSCHANGE;
  if(w==PBT_POWERSETTINGCHANGE&&l){const auto* data=reinterpret_cast<const POWERBROADCAST_SETTING*>(l);changed=IsEqualGUID(data->PowerSetting,acdc_source)||IsEqualGUID(data->PowerSetting,battery_percent);}
  if(changed){if(resume_rgb_pending)arm_resume_rgb();schedule_auto();}
 }
 void session_changed(predator::SessionChange s){
  if(s==predator::SessionChange::Suspend||s==predator::SessionChange::Lock)hide();
  if(s==predator::SessionChange::Lock){session_locked=true;KillTimer(window,resume_rgb_timer);resume_rgb_armed=false;}
  if(s==predator::SessionChange::Unlock){session_locked=false;KillTimer(window,resume_rgb_timer);resume_rgb_armed=false;resume_rgb_pending=true;arm_resume_rgb(unlock_rgb_delay_ms);}
  if(s==predator::SessionChange::Logoff)cancel_resume_rgb();
 }
 void restore_after_resume(){if(!resume_rgb_armed||GetTickCount64()<resume_rgb_due)return;KillTimer(window,resume_rgb_timer);resume_rgb_armed=false;if(closing||session_locked||!resume_rgb_pending)return;
  try{if(launch(L"--restore-unlock"))resume_rgb_pending=false;}catch(...){}
 }
 void change_profile(predator::Profile p){if(closing||direct.joinable())return;menu_query=false;direct_result=255;direct=std::thread([this,p]{try{const bool changed=predator::set_profile(p);direct_result=static_cast<unsigned>(p)+(changed?0u:10u);}catch(...){}});}
 void request_menu(){if(closing||direct.joinable())return;GetCursorPos(&menu_point);menu_query=true;menu_status.reset();direct=std::thread([this]{try{menu_status=predator::profile_status();}catch(...){}});}
 void finish_direct(){if(!direct.joinable())return;direct.join();if(closing)return;if(menu_query){menu_query=false;menu(menu_status,menu_point);if(auto_pending)schedule_auto();return;}if(auto_query){auto_query=false;if(direct_result<=4&&!suspended){show(predator::profile_osd(static_cast<predator::Profile>(direct_result)));gui_notify(profile_message);}else if(direct_result==255&&!suspended)gui_notify(profile_error_message);if(auto_pending)schedule_auto();return;}if(auto_pending)schedule_auto();if(direct_result<=4)show(predator::profile_osd(static_cast<predator::Profile>(direct_result)));gui_notify(profile_message);if(direct_result==255){if(auto h=FindWindowW(predator_ipc::gui_window,nullptr))PostMessageW(h,profile_error_message,0,0);else if(icon_added){auto n=tray_data();n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_WARNING;lstrcpynW(n.szInfoTitle,L"PredatorNative",64);lstrcpynW(n.szInfo,L"No se pudo confirmar el perfil solicitado.",256);Shell_NotifyIconW(NIM_MODIFY,&n);}}}

 void menu(const std::optional<predator::ProfileStatus>& status,POINT pt){auto root=CreatePopupMenu();if(!root)return;AppendMenuW(root,MF_STRING,1,L"Abrir PredatorNative");AppendMenuW(root,MF_SEPARATOR,0,nullptr);std::array<HBITMAP,5> bitmaps{};for(unsigned i=0;i<5;++i){auto p=hotkeys_model::from_tile(i);UINT flags=MF_STRING;if(!status||!(status->available&predator::profile_bit(p)))flags|=MF_GRAYED;if(status&&status->current==p)flags|=MF_CHECKED;AppendMenuW(root,flags,10+i,hotkeys_model::names[i]);bitmaps[i]=menu_icon(static_cast<int>(i));if(bitmaps[i]){MENUITEMINFOW info{};info.cbSize=sizeof(info);info.fMask=MIIM_BITMAP;info.hbmpItem=bitmaps[i];SetMenuItemInfoW(root,10+i,FALSE,&info);}}SetForegroundWindow(window);auto cmd=TrackPopupMenuEx(root,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,pt.x,pt.y,window,nullptr);DestroyMenu(root);for(auto b:bitmaps)if(b)DeleteObject(b);PostMessageW(window,WM_NULL,0,0);if(cmd==1)open_settings();else if(cmd>=10&&cmd<15)change_profile(hotkeys_model::from_tile(cmd-10));}

 void hide() noexcept{if(indicator&&IsWindow(indicator))DestroyWindow(indicator);indicator=nullptr;}
 void show(predator::OsdState state){hide();
  auto i=static_cast<unsigned>(state);if(i>=sizeof(labels)/sizeof(labels[0]))return;
  auto monitor=MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(monitor,&mi))return;
  int dpi=GetDpiForSystem(),width=MulDiv(156,dpi,96),height=MulDiv(156,dpi,96);auto pos=predator::osd_position(mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,width);
  indicator=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED,osd_class,labels[i],WS_POPUP,pos.x,pos.y,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!indicator)return;if(!SetPropW(indicator,L"PredatorNative.IndicatorOwner",&indicator)){DestroyWindow(indicator);indicator=nullptr;return;}SetWindowLongPtrW(indicator,GWLP_USERDATA,static_cast<LONG_PTR>(i));
  SetLayeredWindowAttributes(indicator,0,245,LWA_ALPHA);auto region=CreateRoundRectRgn(0,0,width+1,height+1,MulDiv(14,dpi,96),MulDiv(14,dpi,96));if(region&&!SetWindowRgn(indicator,region,FALSE))DeleteObject(region);
  if(!SetTimer(indicator,1,predator::osd_reference_duration_ms,nullptr)){DestroyWindow(indicator);indicator=nullptr;return;}ShowWindow(indicator,SW_SHOWNOACTIVATE);
 }
};
LRESULT CALLBACK receiver(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_NCCREATE){auto cs=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));}auto host=reinterpret_cast<Host*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_QUERYENDSESSION)return TRUE;if(m==WM_CLOSE){PostQuitMessage(0);return 0;}if(m==WM_DESTROY){PostQuitMessage(0);return 0;}if(host){try{
 if(m==predator_ipc::thermal_alert_message){host->thermal_alert(w);return 0;}
 if(m==predator_ipc::thermal_watch_message)return host->watch_thermal(static_cast<DWORD>(w),reinterpret_cast<HWND>(l))?1:0;
 if(host->closing)return DefWindowProcW(h,m,w,l);
 static unsigned last_page=3; // host process lifetime, never persisted
 if(m==predator_ipc::page_get_message)return last_page+1;
 if(m==predator_ipc::page_set_message){if(w<5)last_page=static_cast<unsigned>(w);return 1;}
 if(m==host->taskbar_created&&m!=0){host->icon_added=false;host->sync_icon();return 0;}
 if(m==tray_message){auto event=LOWORD(l);if(event==WM_CONTEXTMENU||(!host->version4&&event==WM_RBUTTONUP))host->request_menu();else if(event==NIN_SELECT||event==NIN_KEYSELECT||(!host->version4&&event==WM_LBUTTONUP))open_settings();return 0;}
 if(m==WM_TIMER&&w==auto_profile_timer){host->automatic();return 0;}
 if(m==WM_TIMER&&w==resume_rgb_timer){host->restore_after_resume();return 0;}
 if(m==reload_message){host->reload();return 0;}
 if(m==show_profile_message&&w<=4){host->show(predator::profile_osd(static_cast<predator::Profile>(w)));return 0;}
 if(m==WM_POWERBROADCAST)host->power_event(w,l);
 if(m==WM_APP+103&&w<=4)gui_notify(profile_message);
 if(host->runtime&&host->runtime->process(m,w,l))return m==WM_POWERBROADCAST?TRUE:0;
 }catch(...){}}
 return DefWindowProcW(h,m,w,l);}
void register_class(HINSTANCE instance,const wchar_t* name,WNDPROC proc){WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=name;if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Hotkeys window class");}
}
hotkeys_model::Preferences load(){auto p=preferences_store::load().hotkeys;return p;}
void reload_preferences() noexcept {if(auto h=FindWindowW(receiver_class,nullptr))PostMessageW(h,reload_message,0,0);}
void save(hotkeys_model::Preferences p){preferences_store::save_hotkeys(p);reload_preferences();}

bool running() noexcept{return FindWindowW(receiver_class,nullptr)!=nullptr;}
void notify_profile(predator::Profile p) noexcept{if(auto h=FindWindowW(receiver_class,nullptr))PostMessageW(h,show_profile_message,static_cast<WPARAM>(p),0);}
void open_settings() noexcept{try{if(auto h=FindWindowW(predator_ipc::gui_window,nullptr)){PostMessageW(h,WM_CLOSE,0,0);return;}launch(L"");}catch(...){}}
int run(HINSTANCE instance){Handle stop_event{CreateEventW(nullptr,TRUE,FALSE,stop_name)};if(!stop_event.h)return 2;Handle gate{CreateMutexW(nullptr,FALSE,gate_name)};auto last=GetLastError();if(!gate.h)return 2;if(last==ERROR_ALREADY_EXISTS)return 0;ResetEvent(stop_event.h);
 predator::ComSession com;Host host;host.prefs=load();
 // One-time startup registration/repair. Installer registers this task unconditionally.
 try{if(!startup_enabled())startup_enabled(true);}catch(...){}
 register_class(instance,receiver_class,receiver);register_class(instance,osd_class,osd_proc);
 HWND h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,receiver_class,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,&host);if(!h)return 2;host.window=h;
 host.source_notify=RegisterPowerSettingNotification(h,&acdc_source,DEVICE_NOTIFY_WINDOW_HANDLE);host.percent_notify=RegisterPowerSettingNotification(h,&battery_percent,DEVICE_NOTIFY_WINDOW_HANDLE);
 int result=0;try{predator::RuntimeOptions options{};options.profile_button=true;options.profile_mask=host.prefs.profiles;predator::ControllerCallbacks cb;cb.activate=[&](){host.activate();};cb.show_osd=[&](predator::OsdState s){host.show(s);};cb.session=[&](predator::SessionChange s){host.session_changed(s);};host.runtime=std::make_unique<predator::Runtime>(h,WM_APP+100,std::move(cb),predator::Preferences{},options);host.reload();host.schedule_auto(3000);gui_notify(state_message);
 auto stop_host=[&]{if(host.closing)return;host.release_thermal();host.closing=true;KillTimer(h,auto_profile_timer);host.cancel_resume_rgb();host.hide();host.remove_icon();host.runtime->begin_stop();};
 for(;;){HANDLE handles[4]{};int kinds[4]{};DWORD count=0;
  if(!host.closing){handles[count]=stop_event.h;kinds[count++]=0;}
  if(auto worker=host.runtime->worker_handle()){handles[count]=worker;kinds[count++]=1;}
  if(host.direct.joinable()){handles[count]=host.direct.native_handle();kinds[count++]=2;}
  if(host.thermal_process.h){handles[count]=host.thermal_process.h;kinds[count++]=3;}
  if(host.closing&&!count)break;
  auto r=MsgWaitForMultipleObjectsEx(count,handles,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  if(r<WAIT_OBJECT_0+count){switch(kinds[r-WAIT_OBJECT_0]){case 0:stop_host();break;case 1:host.runtime->worker_finished();break;case 2:host.finish_direct();break;case 3:host.thermal_finished();break;}continue;}
  if(r!=WAIT_OBJECT_0+count){result=2;break;}
  MSG m{};if(!PeekMessageW(&m,nullptr,0,0,PM_REMOVE))continue;if(m.message==WM_QUIT){stop_host();continue;}TranslateMessage(&m);DispatchMessageW(&m);
 }

 }catch(...){result=2;}if(host.direct.joinable())host.direct.join();host.runtime.reset();host.hide();host.remove_icon();if(host.source_notify)UnregisterPowerSettingNotification(host.source_notify);if(host.percent_notify)UnregisterPowerSettingNotification(host.percent_notify);if(IsWindow(h))DestroyWindow(h);CloseHandle(gate.h);gate.h=nullptr;gui_notify(state_message);return result;
}
}
