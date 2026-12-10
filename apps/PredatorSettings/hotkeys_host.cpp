#include "hotkeys_host.hpp"
#include "predator/runtime.hpp"
#include "predator/wmi.hpp"
#include "predator/activation.hpp"
#include "predator/osd.hpp"
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace hotkeys_host { namespace {
constexpr wchar_t gate_name[]=L"Local\\PredatorSettings.Hotkeys.PHN16-73";
constexpr wchar_t stop_name[]=L"Local\\PredatorSettings.Hotkeys.Stop.PHN16-73";
constexpr wchar_t receiver_class[]=L"PredatorSettings.Hotkeys.Native";
constexpr wchar_t osd_class[]=L"PredatorSettings.Hotkeys.Indicator";
struct Handle {HANDLE h=nullptr;~Handle(){if(h)CloseHandle(h);} };
std::filesystem::path executable(){std::wstring p(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,p.data(),static_cast<DWORD>(p.size()));if(!n||n>=p.size())throw std::runtime_error("Executable path");p.resize(n);return p;}
bool launch(const wchar_t* args){auto exe=executable();std::wstring cmd=L"\""+exe.wstring()+L"\"";if(*args){cmd+=L" ";cmd+=args;}STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return false;CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;}
constexpr const wchar_t* labels[]={L"Turbo",L"Rendimiento",L"Equilibrado",L"Silencioso",L"Eco",L"Mayúsculas activadas",L"Mayúsculas desactivadas",L"Bloq Num activado",L"Bloq Num desactivado",L"Micrófono silenciado",L"Micrófono activo",L"Panel táctil desactivado",L"Panel táctil activado"};
LRESULT CALLBACK osd_proc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){case WM_TIMER:if(w==1){KillTimer(h,1);DestroyWindow(h);return 0;}break;case WM_MOUSEACTIVATE:return MA_NOACTIVATE;case WM_NCHITTEST:return HTTRANSPARENT;case WM_ERASEBKGND:return 1;case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);SetDCBrushColor(dc,RGB(30,30,30));FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));auto font=CreateFontW(-MulDiv(16,GetDpiForWindow(h),96),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto old=SelectObject(dc,font?static_cast<HGDIOBJ>(font):GetStockObject(DEFAULT_GUI_FONT));wchar_t s[128]{};GetWindowTextW(h,s,128);DrawTextW(dc,s,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);SelectObject(dc,old);if(font)DeleteObject(font);EndPaint(h,&ps);return 0;}}
 return DefWindowProcW(h,m,w,l);}
struct Host {
 std::unique_ptr<predator::Runtime> runtime;predator::Osd original;HWND indicator{};std::filesystem::path assets;
 ~Host(){hide();}
 void hide() noexcept{original.hide();if(indicator&&IsWindow(indicator))DestroyWindow(indicator);indicator=nullptr;}
 void show(predator::OsdState state){hide();if(!assets.empty()){try{original.show(state,assets);return;}catch(...){original.hide();}}
  auto i=static_cast<unsigned>(state);if(i>=sizeof(labels)/sizeof(labels[0]))return;
  auto monitor=MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(monitor,&mi))return;
  int dpi=GetDpiForSystem(),width=MulDiv(244,dpi,96),height=MulDiv(50,dpi,96);auto pos=predator::osd_position(mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,width);
  indicator=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,osd_class,labels[i],WS_POPUP,pos.x,pos.y,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!indicator)return;
  auto region=CreateRoundRectRgn(0,0,width+1,height+1,MulDiv(14,dpi,96),MulDiv(14,dpi,96));if(region&&!SetWindowRgn(indicator,region,FALSE))DeleteObject(region);
  if(!SetTimer(indicator,1,predator::osd_reference_duration_ms,nullptr)){DestroyWindow(indicator);indicator=nullptr;return;}ShowWindow(indicator,SW_SHOWNOACTIVATE);
 }
};
LRESULT CALLBACK receiver(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_NCCREATE){auto cs=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));}auto host=reinterpret_cast<Host*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_CLOSE){PostQuitMessage(0);return 0;}if(m==WM_DESTROY){PostQuitMessage(0);return 0;}if(host&&host->runtime){try{if(host->runtime->process(m,w,l))return m==WM_POWERBROADCAST?TRUE:0;}catch(...){}}
 return DefWindowProcW(h,m,w,l);}
void register_class(HINSTANCE instance,const wchar_t* name,WNDPROC proc){WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=name;if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Hotkeys window class");}
}
bool start() noexcept{try{Handle gate{OpenMutexW(SYNCHRONIZE,FALSE,gate_name)};if(gate.h)return true;return launch(L"--hotkeys");}catch(...){return false;}}
bool stop() noexcept{Handle signal{OpenEventW(EVENT_MODIFY_STATE,FALSE,stop_name)};return signal.h&&SetEvent(signal.h);}
void open_settings() noexcept{try{if(auto h=FindWindowW(L"PredatorSettings.Native",nullptr)){predator::restore_window(h);return;}launch(L"");}catch(...){}}
int run(HINSTANCE instance){Handle stop_event{CreateEventW(nullptr,TRUE,FALSE,stop_name)};if(!stop_event.h)return 2;Handle gate{CreateMutexW(nullptr,FALSE,gate_name)};auto last=GetLastError();if(!gate.h)return 2;if(last==ERROR_ALREADY_EXISTS)return 0;ResetEvent(stop_event.h);
 predator::ComSession com;Host host;auto dir=executable().parent_path()/L"OSD";if(std::filesystem::is_directory(dir))host.assets=std::move(dir);
 register_class(instance,receiver_class,receiver);register_class(instance,osd_class,osd_proc);
 HWND h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,receiver_class,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,&host);if(!h)return 2;
 int result=0;try{predator::RuntimeOptions options{};options.profile_button=true;predator::ControllerCallbacks cb;cb.activate=[](){open_settings();};cb.show_osd=[&](predator::OsdState s){host.show(s);};cb.session=[&](predator::SessionChange s){if(s==predator::SessionChange::Suspend||s==predator::SessionChange::Lock)host.hide();};host.runtime=std::make_unique<predator::Runtime>(h,WM_APP+100,std::move(cb),predator::Preferences{},options);
 bool quit=false;while(!quit){auto r=MsgWaitForMultipleObjectsEx(1,&stop_event.h,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);if(r==WAIT_OBJECT_0)break;if(r!=WAIT_OBJECT_0+1){result=2;break;}MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){quit=true;break;}TranslateMessage(&m);DispatchMessageW(&m);if(WaitForSingleObject(stop_event.h,0)==WAIT_OBJECT_0){quit=true;break;}}}
 }catch(...){result=2;}host.runtime.reset();host.hide();if(IsWindow(h))DestroyWindow(h);return result;
}
}
