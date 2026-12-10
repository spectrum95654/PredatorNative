#include "predator_version.hpp"
#include "hotkeys_host.hpp"
#include "predator/runtime.hpp"
#include "predator/wmi.hpp"
#include "predator/activation.hpp"
#include "predator/osd_protocol.hpp"
#include "predator/profiles.hpp"
#include "dark_ui.hpp"
#include <shellapi.h>
#include <fstream>
#include <thread>
#include <array>
#include <sstream>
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
constexpr UINT tray_message=WM_APP+205,reload_message=WM_APP+206,show_profile_message=WM_APP+207;
constexpr UINT tray_id=1;
void gui_notify(UINT message,WPARAM w=0) noexcept {if(auto h=FindWindowW(L"PredatorSettings.Native",nullptr))PostMessageW(h,message,w,0);}
std::filesystem::path preferences_path(){DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);if(!n)throw std::runtime_error("LOCALAPPDATA");std::wstring p(n,L'\0');DWORD len=GetEnvironmentVariableW(L"LOCALAPPDATA",p.data(),n);if(!len||len>=n)throw std::runtime_error("LOCALAPPDATA");p.resize(len);return std::filesystem::path(p)/L"PredatorNative"/L"Hotkeys"/L"settings.ini";}
HICON tray_icon(){return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0));}
HBITMAP menu_icon(int i){BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=16;bi.bmiHeader.biHeight=-16;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;void* pixels{};auto dc=CreateCompatibleDC(nullptr);if(!dc)return nullptr;auto bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);if(!bm){DeleteDC(dc);return nullptr;}auto old=SelectObject(dc,bm);dark_ui::fill(dc,{0,0,16,16},RGB(255,255,255));dark_ui::profile_icon(dc,8,8,14,i,RGB(0,0,0));GdiFlush();auto* data=static_cast<DWORD*>(pixels);const auto c=GetSysColor(COLOR_MENUTEXT);for(int p=0;p<256;++p){unsigned a=255-(data[p]&255);data[p]=(a<<24)|((GetRValue(c)*a/255)<<16)|((GetGValue(c)*a/255)<<8)|(GetBValue(c)*a/255);}SelectObject(dc,old);DeleteDC(dc);return bm;}

struct Handle {HANDLE h=nullptr;~Handle(){if(h)CloseHandle(h);} };
std::filesystem::path executable(){std::wstring p(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,p.data(),static_cast<DWORD>(p.size()));if(!n||n>=p.size())throw std::runtime_error("Executable path");p.resize(n);return p;}
bool launch(const wchar_t* args){auto exe=executable();std::wstring cmd=L"\""+exe.wstring()+L"\"";if(*args){cmd+=L" ";cmd+=args;}STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return false;CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;}
constexpr const wchar_t* labels[]={L"Turbo",L"Rendimiento",L"Equilibrado",L"Silencioso",L"Eco",L"Mayúsculas activadas",L"Mayúsculas desactivadas",L"Bloq Num activado",L"Bloq Num desactivado",L"Micrófono silenciado",L"Micrófono activo",L"Panel táctil desactivado",L"Panel táctil activado"};
LRESULT CALLBACK osd_proc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){case WM_NCDESTROY:if(auto owner=static_cast<HWND*>(GetPropW(h,L"PredatorNative.IndicatorOwner"))){*owner=nullptr;RemovePropW(h,L"PredatorNative.IndicatorOwner");}break;case WM_TIMER:if(w==1){KillTimer(h,1);DestroyWindow(h);return 0;}break;case WM_MOUSEACTIVATE:return MA_NOACTIVATE;case WM_NCHITTEST:return HTTRANSPARENT;case WM_ERASEBKGND:return 1;case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);SetDCBrushColor(dc,RGB(30,30,30));FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));auto font=CreateFontW(-MulDiv(16,GetDpiForWindow(h),96),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto old=SelectObject(dc,font?static_cast<HGDIOBJ>(font):GetStockObject(DEFAULT_GUI_FONT));wchar_t s[128]{};GetWindowTextW(h,s,128);int dpi=GetDpiForWindow(h),sz=MulDiv(45,dpi,96),cx=(r.left+r.right)/2,cy=MulDiv(43,dpi,96);auto state=static_cast<int>(GetWindowLongPtrW(h,GWLP_USERDATA));
 if(state>=0&&state<5){const COLORREF colors[]={RGB(245,121,98),RGB(241,189,85),RGB(85,184,239),RGB(185,200,234),RGB(101,201,139)};dark_ui::profile_icon(dc,cx,cy,sz,4-state,colors[state]);}
 else {int saved=SaveDC(dc);SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,24,24,nullptr);SetViewportExtEx(dc,sz,sz,nullptr);SetViewportOrgEx(dc,cx-sz/2,cy-sz/2,nullptr);auto pen=CreatePen(PS_SOLID,2,RGB(255,255,255));SelectObject(dc,pen);SelectObject(dc,GetStockObject(NULL_BRUSH));auto line=[&](int x,int y,int a,int b){MoveToEx(dc,x,y,nullptr);LineTo(dc,a,b);};
 if(state==5||state==6){POINT arrow[]={{12,2},{3,11},{8,11},{8,19},{16,19},{16,11},{21,11},{12,2}};Polyline(dc,arrow,8);}else if(state==7||state==8){RoundRect(dc,3,3,21,21,4,4);line(8,7,8,17);Ellipse(dc,12,7,18,17);}else if(state==9||state==10){RoundRect(dc,9,2,15,15,6,6);Arc(dc,5,6,19,19,5,10,19,10);line(12,19,12,22);line(8,22,16,22);}else{RoundRect(dc,2,4,22,20,4,4);line(2,15,22,15);line(12,15,12,20);}
 if(state==6||state==8||state==9||state==11)line(2,2,22,22);RestoreDC(dc,saved);DeleteObject(pen);}
 r.top=MulDiv(76,dpi,96);r.left+=MulDiv(7,dpi,96);r.right-=MulDiv(7,dpi,96);DrawTextW(dc,s,-1,&r,DT_CENTER|DT_VCENTER|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,old);if(font)DeleteObject(font);EndPaint(h,&ps);return 0;}}
 return DefWindowProcW(h,m,w,l);}
struct Host {
 std::unique_ptr<predator::Runtime> runtime;HWND indicator{};
 hotkeys_model::Preferences prefs{};HWND window{};HICON icon{};bool icon_added=false,version4=false;UINT taskbar_created=RegisterWindowMessageW(L"TaskbarCreated");std::thread direct;bool closing=false,menu_query=false;unsigned direct_result=255;std::optional<predator::ProfileStatus> menu_status;POINT menu_point{};
 ~Host(){if(direct.joinable())direct.join();remove_icon();if(icon)DestroyIcon(icon);hide();}
 NOTIFYICONDATAW tray_data(){NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=window;n.uID=tray_id;n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_SHOWTIP;n.uCallbackMessage=tray_message;n.hIcon=icon;lstrcpynW(n.szTip,L"PredatorSense Native",static_cast<int>(sizeof(n.szTip)/sizeof(wchar_t)));return n;}
 void remove_icon(){if(icon_added){auto n=tray_data();Shell_NotifyIconW(NIM_DELETE,&n);icon_added=false;}}
 void sync_icon(){if(!prefs.tray){remove_icon();return;}if(icon_added)return;if(!icon)icon=tray_icon();if(!icon)return;auto n=tray_data();icon_added=Shell_NotifyIconW(NIM_ADD,&n)!=FALSE;if(icon_added){n.uVersion=NOTIFYICON_VERSION_4;version4=Shell_NotifyIconW(NIM_SETVERSION,&n)!=FALSE;}}
 void reload(){prefs=load();if(runtime)runtime->profile_mask(prefs.profiles);sync_icon();}
 void activate(){if(prefs.action==0)open_settings();else if(prefs.action==1)ShellExecuteW(nullptr,L"open",L"taskmgr.exe",nullptr,nullptr,SW_SHOWNORMAL);}
 void change_profile(predator::Profile p){if(closing||direct.joinable())return;menu_query=false;direct_result=255;direct=std::thread([this,p]{try{predator::ComSession com;auto before=predator::get_profile();predator::set_profile(p);direct_result=static_cast<unsigned>(p)+(before==p?10u:0u);}catch(...){}});}
 void request_menu(){if(closing||direct.joinable())return;GetCursorPos(&menu_point);menu_query=true;menu_status.reset();direct=std::thread([this]{try{predator::ComSession com;menu_status=predator::profile_status();}catch(...){}});}
 void finish_direct(){if(!direct.joinable())return;direct.join();if(closing)return;if(menu_query){menu_query=false;if(prefs.tray)menu(menu_status,menu_point);return;}if(direct_result<=4)show(predator::profile_osd(static_cast<predator::Profile>(direct_result)));gui_notify(profile_message);if(direct_result==255)MessageBoxW(window,L"No se pudo confirmar el perfil solicitado.",L"PredatorSense Native",MB_OK|MB_ICONWARNING);}

 void menu(const std::optional<predator::ProfileStatus>& status,POINT pt){auto root=CreatePopupMenu();if(!root)return;AppendMenuW(root,MF_STRING,1,L"Abrir PredatorSense Native");AppendMenuW(root,MF_SEPARATOR,0,nullptr);AppendMenuW(root,MF_STRING|MF_GRAYED,0,L"Perfiles de rendimiento");std::array<HBITMAP,5> bitmaps{};for(unsigned i=0;i<5;++i){auto p=hotkeys_model::from_tile(i);UINT flags=MF_STRING;if(!status||!(status->available&predator::profile_bit(p)))flags|=MF_GRAYED;if(status&&status->current==p)flags|=MF_CHECKED;AppendMenuW(root,flags,10+i,hotkeys_model::names[i]);bitmaps[i]=menu_icon(static_cast<int>(i));if(bitmaps[i]){MENUITEMINFOW info{};info.cbSize=sizeof(info);info.fMask=MIIM_BITMAP;info.hbmpItem=bitmaps[i];SetMenuItemInfoW(root,10+i,FALSE,&info);}}AppendMenuW(root,MF_SEPARATOR,0,nullptr);AppendMenuW(root,MF_STRING|MF_GRAYED,0,L"PredatorSense Native v" PREDATOR_VERSION_W);AppendMenuW(root,MF_STRING|MF_GRAYED,0,L"By Abel Elias Ledo Amachi");AppendMenuW(root,MF_SEPARATOR,0,nullptr);AppendMenuW(root,MF_STRING,2,L"Salir");SetForegroundWindow(window);auto cmd=TrackPopupMenuEx(root,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,pt.x,pt.y,window,nullptr);DestroyMenu(root);for(auto b:bitmaps)if(b)DeleteObject(b);PostMessageW(window,WM_NULL,0,0);if(cmd==1)open_settings();else if(cmd==2)PostMessageW(window,WM_CLOSE,0,0);else if(cmd>=10&&cmd<15)change_profile(hotkeys_model::from_tile(cmd-10));}

 void hide() noexcept{if(indicator&&IsWindow(indicator))DestroyWindow(indicator);indicator=nullptr;}
 void show(predator::OsdState state){if(!hotkeys_model::osd_enabled(prefs,state))return;hide();
  auto i=static_cast<unsigned>(state);if(i>=sizeof(labels)/sizeof(labels[0]))return;
  auto monitor=MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(monitor,&mi))return;
  int dpi=GetDpiForSystem(),width=MulDiv(178,dpi,96),height=MulDiv(128,dpi,96);auto pos=predator::osd_position(mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,width);
  indicator=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED,osd_class,labels[i],WS_POPUP,pos.x,pos.y,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!indicator)return;if(!SetPropW(indicator,L"PredatorNative.IndicatorOwner",&indicator)){DestroyWindow(indicator);indicator=nullptr;return;}SetWindowLongPtrW(indicator,GWLP_USERDATA,static_cast<LONG_PTR>(i));
  SetLayeredWindowAttributes(indicator,0,245,LWA_ALPHA);auto region=CreateRoundRectRgn(0,0,width+1,height+1,MulDiv(14,dpi,96),MulDiv(14,dpi,96));if(region&&!SetWindowRgn(indicator,region,FALSE))DeleteObject(region);
  if(!SetTimer(indicator,1,predator::osd_reference_duration_ms,nullptr)){DestroyWindow(indicator);indicator=nullptr;return;}ShowWindow(indicator,SW_SHOWNOACTIVATE);
 }
};
LRESULT CALLBACK receiver(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_NCCREATE){auto cs=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));}auto host=reinterpret_cast<Host*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_CLOSE){PostQuitMessage(0);return 0;}if(m==WM_DESTROY){PostQuitMessage(0);return 0;}if(host){try{
 if(host->closing)return DefWindowProcW(h,m,w,l);
 if(m==host->taskbar_created&&m!=0){host->icon_added=false;host->sync_icon();return 0;}
 if(m==tray_message){auto event=LOWORD(l);if(event==WM_CONTEXTMENU||(!host->version4&&event==WM_RBUTTONUP))host->request_menu();else if(event==WM_LBUTTONDBLCLK||event==NIN_KEYSELECT)open_settings();return 0;}
 if(m==reload_message){host->reload();return 0;}
 if(m==show_profile_message&&w<=4){host->show(predator::profile_osd(static_cast<predator::Profile>(w)));return 0;}
 if(m==WM_APP+103&&w<=4)gui_notify(profile_message);
 if(host->runtime&&host->runtime->process(m,w,l))return m==WM_POWERBROADCAST?TRUE:0;
 }catch(...){}}
 return DefWindowProcW(h,m,w,l);}
void register_class(HINSTANCE instance,const wchar_t* name,WNDPROC proc){WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=name;if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Hotkeys window class");}
}
hotkeys_model::Preferences load(){auto path=preferences_path();if(!std::filesystem::exists(path))return {};std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("Hotkeys preferences");std::string line;hotkeys_model::Preferences p;unsigned seen=0;while(std::getline(in,line)){if(line.size()>64)throw std::runtime_error("Hotkeys preference length");if(!line.empty()&&line.back()=='\r')line.pop_back();auto eq=line.find('=');if(eq==std::string::npos)throw std::runtime_error("Hotkeys preference");auto k=line.substr(0,eq),v=line.substr(eq+1);if(v.empty()||v.size()>2||v.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("Hotkeys preference value");unsigned n=static_cast<unsigned>(std::stoul(v));unsigned bit=0;if(k=="version"&&n==1)bit=1;else if(k=="profiles"){p.profiles=n;bit=2;}else if(k=="osd"){p.osd=n;bit=4;}else if(k=="action"){p.action=n;bit=8;}else if(k=="tray"&&n<=1){p.tray=n!=0;bit=16;}if(!bit||(seen&bit))throw std::runtime_error("Invalid Hotkeys preference");seen|=bit;}if(in.bad()||seen!=31||!hotkeys_model::valid(p))throw std::runtime_error("Invalid Hotkeys settings");return p;}
void save(hotkeys_model::Preferences p){if(!hotkeys_model::valid(p))throw std::invalid_argument("Hotkeys preferences");auto path=preferences_path();std::filesystem::create_directories(path.parent_path());auto tmp=path;tmp+=L".tmp";try{std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out<<"version=1\nprofiles="<<p.profiles<<"\nosd="<<p.osd<<"\naction="<<p.action<<"\ntray="<<p.tray<<"\n";out.close();if(!out||!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Hotkeys settings save");}catch(...){std::error_code ec;std::filesystem::remove(tmp,ec);throw;}if(auto h=FindWindowW(receiver_class,nullptr))PostMessageW(h,reload_message,0,0);}
bool running() noexcept{return FindWindowW(receiver_class,nullptr)!=nullptr;}
void notify_profile(predator::Profile p) noexcept{if(auto h=FindWindowW(receiver_class,nullptr))PostMessageW(h,show_profile_message,static_cast<WPARAM>(p),0);}
bool start() noexcept{try{Handle gate{OpenMutexW(SYNCHRONIZE,FALSE,gate_name)};if(gate.h)return true;return launch(L"--hotkeys");}catch(...){return false;}}
bool stop() noexcept{Handle signal{OpenEventW(EVENT_MODIFY_STATE,FALSE,stop_name)};if(!signal.h||!SetEvent(signal.h))return false;if(auto h=FindWindowW(receiver_class,nullptr))PostMessageW(h,WM_CANCELMODE,0,0);return true;}
void open_settings() noexcept{try{if(auto h=FindWindowW(L"PredatorSettings.Native",nullptr)){predator::restore_window(h);return;}launch(L"");}catch(...){}}
int run(HINSTANCE instance){Handle stop_event{CreateEventW(nullptr,TRUE,FALSE,stop_name)};if(!stop_event.h)return 2;Handle gate{CreateMutexW(nullptr,FALSE,gate_name)};auto last=GetLastError();if(!gate.h)return 2;if(last==ERROR_ALREADY_EXISTS)return 0;ResetEvent(stop_event.h);
 predator::ComSession com;Host host;host.prefs=load();
 register_class(instance,receiver_class,receiver);register_class(instance,osd_class,osd_proc);
 HWND h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,receiver_class,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,&host);if(!h)return 2;host.window=h;
 int result=0;try{predator::RuntimeOptions options{};options.profile_button=true;options.profile_mask=host.prefs.profiles;predator::ControllerCallbacks cb;cb.activate=[&](){host.activate();};cb.show_osd=[&](predator::OsdState s){host.show(s);};cb.session=[&](predator::SessionChange s){if(s==predator::SessionChange::Suspend||s==predator::SessionChange::Lock)host.hide();};host.runtime=std::make_unique<predator::Runtime>(h,WM_APP+100,std::move(cb),predator::Preferences{},options);host.reload();gui_notify(state_message);
 auto stop_host=[&]{if(host.closing)return;host.closing=true;host.hide();host.remove_icon();host.runtime->begin_stop();};
 for(;;){HANDLE handles[3]{};int kinds[3]{};DWORD count=0;
  if(!host.closing){handles[count]=stop_event.h;kinds[count++]=0;}
  if(auto worker=host.runtime->worker_handle()){handles[count]=worker;kinds[count++]=1;}
  if(host.direct.joinable()){handles[count]=host.direct.native_handle();kinds[count++]=2;}
  if(host.closing&&!count)break;
  auto r=MsgWaitForMultipleObjectsEx(count,handles,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  if(r<WAIT_OBJECT_0+count){switch(kinds[r-WAIT_OBJECT_0]){case 0:stop_host();break;case 1:host.runtime->worker_finished();break;case 2:host.finish_direct();break;}continue;}
  if(r!=WAIT_OBJECT_0+count){result=2;break;}
  MSG m{};if(!PeekMessageW(&m,nullptr,0,0,PM_REMOVE))continue;if(m.message==WM_QUIT){stop_host();continue;}TranslateMessage(&m);DispatchMessageW(&m);
 }

 }catch(...){result=2;}if(host.direct.joinable())host.direct.join();host.runtime.reset();host.hide();host.remove_icon();if(IsWindow(h))DestroyWindow(h);CloseHandle(gate.h);gate.h=nullptr;gui_notify(state_message);return result;
}
}
