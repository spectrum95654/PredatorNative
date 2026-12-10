#pragma once
#include "hotkeys_host.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#include "predator/profiles.hpp"
#include "predator/wmi.hpp"
#include <thread>
#include <map>
#include <vector>
#include <array>
#include <optional>
#include <stdexcept>
namespace hotkeys_panel {
inline constexpr int card_extra=hotkeys_model::layout::card_extra;
inline constexpr int profile_card=820, tile=821, cycle=826, active=831, startup=832, tray=833, osd=834, action=839;
inline constexpr int section_cycle=840,section_keys=841,section_osd=842;
inline constexpr UINT_PTR state_timer=21;
inline constexpr GUID source_guid={0x5d3e9a59,0xe9d5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};
inline constexpr GUID percent_guid={0xa7ad8041,0xb45a,0x4cae,{0x87,0xa3,0xee,0xcb,0xb4,0x68,0xa9,0xe1}};
class Panel {
 HWND parent{},current{},state_label{},active_button{},startup_button{},tray_button{},action_combo{};
 std::array<HWND,5> tiles{},cycles{},osds{};std::vector<HWND> controls;std::array<std::vector<HWND>,3> sections;std::array<HWND,3> headers{};std::array<bool,3> expanded{};std::map<HWND,POINT> base_positions;int section=-1;
 HFONT font{},heading{};int dpi=96,top=0;bool shown=false,loaded=false,transition=false,window_visible=true;
 hotkeys_model::Preferences prefs{};std::optional<predator::ProfileStatus> observed;std::optional<bool> auto_start;
 HPOWERNOTIFY source_notify{},percent_notify{};
 std::thread worker;bool pending=false,task_pending=false;
 struct Result {std::optional<predator::ProfileStatus> profile;std::optional<bool> task;bool did_profile=false,did_task=false,failed=false;std::optional<predator::Profile> changed;};Result result;
 int px(int n)const{return MulDiv(n,dpi,96);}
 HWND control(const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int ht,int id=0,bool bold=false){auto h=CreateWindowExW(0,cls,text,WS_CHILD|WS_CLIPSIBLINGS|dark_ui::style_for(cls,style),px(x),px(top+y),px(w),px(ht),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!h)throw std::runtime_error("Hotkeys control");SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(bold?heading:font),TRUE);dark_ui::attach(h,cls,style);controls.push_back(h);if(section>=0)sections[section].push_back(h);return h;}
 HWND toggle(const wchar_t* label,int y,int id){control(L"STATIC",label,0,29,y+5,405,23);return control(L"BUTTON",label,BS_OWNERDRAW|WS_TABSTOP,448,y,44,27,id);}
 void enable(HWND h,bool v){EnableWindow(h,v);InvalidateRect(h,nullptr,FALSE);}
 void error(const wchar_t* s){MessageBoxW(parent,s,L"PredatorSense Native",MB_OK|MB_ICONWARNING);}
 void sync(){if(!parent)return;bool running=hotkeys_host::running();SetWindowTextW(state_label,transition?L"Cambiando…":running?L"Activo":L"Inactivo");enable(active_button,!transition&&loaded);enable(startup_button,auto_start.has_value()&&!worker.joinable());enable(tray_button,loaded);for(unsigned i=0;i<5;++i){auto p=hotkeys_model::from_tile(i);auto bit=predator::profile_bit(p);enable(tiles[i],observed&&(observed->available&bit)&&!worker.joinable());const auto checked=(prefs.profiles&bit)?BST_CHECKED:BST_UNCHECKED;if(SendMessageW(cycles[i],BM_GETCHECK,0,0)!=checked)SendMessageW(cycles[i],BM_SETCHECK,checked,0);const bool can_check=loaded&&prefs.profiles!=bit;if((IsWindowEnabled(cycles[i])!=FALSE)!=can_check)enable(cycles[i],can_check);enable(osds[i],loaded);}SendMessageW(action_combo,CB_SETCURSEL,prefs.action,0);enable(action_combo,loaded);InvalidateRect(current,nullptr,FALSE);}
 void start_work(std::optional<predator::Profile> target={},bool read_task=false,std::optional<bool> task={}){
  if(worker.joinable()){pending=true;task_pending|=read_task;return;}result={};
  worker=std::thread([this,target,read_task,task]{Result r;
   if(read_task||task){r.did_task=true;try{if(task)hotkeys_host::startup_enabled(*task);r.task=hotkeys_host::startup_enabled();}catch(...){r.failed=task.has_value();try{r.task=hotkeys_host::startup_enabled();}catch(...){}}}
   if(!task||target){r.did_profile=true;try{predator::ComSession com;if(target){auto before=predator::get_profile();try{predator::set_profile(*target);if(before!=*target)r.changed=*target;}catch(...){r.failed=true;}}r.profile=predator::profile_status();}catch(...){if(target)r.failed=true;}}
   result=std::move(r);
  });sync();
 }
 void persist(hotkeys_model::Preferences p){try{hotkeys_host::save(p);prefs=p;}catch(...){error(L"No se pudieron guardar las preferencias de PredatorHotkeys.");}sync();}
 void notifications(bool on){if(on){if(!source_notify)source_notify=RegisterPowerSettingNotification(parent,&source_guid,DEVICE_NOTIFY_WINDOW_HANDLE);if(!percent_notify)percent_notify=RegisterPowerSettingNotification(parent,&percent_guid,DEVICE_NOTIFY_WINDOW_HANDLE);}else{if(source_notify)UnregisterPowerSettingNotification(source_notify);if(percent_notify)UnregisterPowerSettingNotification(percent_notify);source_notify=percent_notify=nullptr;}}
 void frame(HDC dc,int y,int ht){int saved=SaveDC(dc);SelectObject(dc,GetStockObject(NULL_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,dark_ui::line);RoundRect(dc,px(16),px(top+y),px(504),px(top+y+ht),px(9),px(9));RestoreDC(dc,saved);}
 bool toggle_value(int id)const{if(id==active)return hotkeys_host::running();if(id==startup)return auto_start.value_or(false);if(id==tray)return prefs.tray;return (prefs.osd&(1u<<(id-osd)))!=0;}
public:
 ~Panel(){if(worker.joinable())worker.join();}
 void create(HWND h,HFONT f,HFONT title,int d,int y){parent=h;font=f;heading=title;dpi=d;top=y;
  control(L"STATIC",L"Perfiles de rendimiento",0,29,8,460,19,0,true);
  control(L"STATIC",L"Perfil actual",0,29,28,460,17);
  current=control(L"BUTTON",L"Perfil actual",BS_OWNERDRAW,29,46,462,hotkeys_model::layout::card_height,profile_card);
  control(L"STATIC",L"Seleccionar perfil",0,29,116+card_extra,460,17);
  for(unsigned i=0;i<5;++i)tiles[i]=control(L"BUTTON",hotkeys_model::names[i],BS_OWNERDRAW|WS_TABSTOP,29+93*static_cast<int>(i),135+card_extra,90,47,tile+static_cast<int>(i));
  headers[0]=control(L"BUTTON",L"Ciclo de perfiles ▾",WS_TABSTOP,16,190+card_extra,488,30,section_cycle);
  section=0;for(unsigned i=0;i<5;++i)cycles[i]=control(L"BUTTON",hotkeys_model::names[i],BS_AUTOCHECKBOX|WS_TABSTOP,29,225+card_extra+24*static_cast<int>(i),462,23,cycle+static_cast<int>(i));
  section=-1;headers[1]=control(L"BUTTON",L"Teclas especiales ▾",WS_TABSTOP,16,228+card_extra,488,30,section_keys);
  section=1;state_label=control(L"STATIC",L"Inactivo",SS_RIGHT,371,263+card_extra,120,18);control(L"STATIC",L"Estado del proceso",0,29,263+card_extra,310,18);
  active_button=toggle(L"Activar Predator Hotkeys",285+card_extra,active);startup_button=toggle(L"Iniciar con Windows",313+card_extra,startup);tray_button=toggle(L"Mostrar icono en la bandeja",341+card_extra,tray);
  control(L"STATIC",L"Botón Predator",0,29,374+card_extra,460,18,0,true);action_combo=control(L"ComboBox",L"",CBS_DROPDOWNLIST|WS_TABSTOP,29,395+card_extra,462,120,action);
  for(auto s:{L"Abrir PredatorSense Native",L"Administrador de tareas",L"Sin acción"})SendMessageW(action_combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
  section=-1;headers[2]=control(L"BUTTON",L"Indicadores OSD ▾",WS_TABSTOP,16,266+card_extra,488,30,section_osd);
  section=2;const wchar_t* labels[]={L"Perfiles de rendimiento",L"Bloqueo de mayúsculas",L"Bloqueo numérico",L"Micrófono",L"Panel táctil"};for(unsigned i=0;i<5;++i)osds[i]=toggle(labels[i],301+card_extra+26*static_cast<int>(i),osd+static_cast<int>(i));section=-1;
  layout();
 }
 int height()const{return 304+card_extra+(expanded[0]?125:0)+(expanded[1]?172:0)+(expanded[2]?135:0);}
 void layout(){const int base[]={190+card_extra,228+card_extra,266+card_extra},extra[]={125,172,135};int shift=0;for(int i=0;i<3;++i){SetWindowPos(headers[i],nullptr,px(16),px(top+base[i]+shift),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);const wchar_t* down[]={L"Ciclo de perfiles ▾",L"Teclas especiales ▾",L"Indicadores OSD ▾"};const wchar_t* up[]={L"Ciclo de perfiles ▴",L"Teclas especiales ▴",L"Indicadores OSD ▴"};SetWindowTextW(headers[i],expanded[i]?up[i]:down[i]);
  for(auto c:sections[i]){RECT r{};GetWindowRect(c,&r);POINT pt{r.left,r.top};ScreenToClient(parent,&pt); // positions below are captured once, before first move
   if(!base_positions.count(c))base_positions[c]=pt;
   auto b=base_positions[c];SetWindowPos(c,nullptr,b.x,b.y+px(shift),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);ShowWindow(c,shown&&expanded[i]?SW_SHOW:SW_HIDE);}
  if(expanded[i])shift+=extra[i];}}
 void show(bool on){bool entering=on&&!shown;shown=on;for(auto h:controls)if(!base_positions.count(h))ShowWindow(h,on?SW_SHOW:SW_HIDE);layout();notifications(on&&window_visible&&!IsIconic(parent));if(!on){pending=task_pending=false;InvalidateRect(parent,nullptr,TRUE);return;}if(entering){try{prefs=hotkeys_host::load();loaded=true;}catch(...){loaded=false;}observed.reset();auto_start.reset();sync();start_work({},true);}else sync();InvalidateRect(parent,nullptr,TRUE);}
 void visible(bool on){bool restored=on&&!window_visible;window_visible=on;notifications(shown&&on);if(shown&&restored)refresh();}
 void paint(HDC dc){if(!shown)return;frame(dc,2,183+card_extra);}
 bool draw(const DRAWITEMSTRUCT& d){int id=static_cast<int>(d.CtlID);auto r=d.rcItem;auto dc=d.hDC;
  if(id==profile_card){
   dark_ui::fill(dc,r,dark_ui::bg);dark_ui::rounded(dc,r,px(9),observed?RGB(231,242,251):dark_ui::tab,observed?dark_ui::outline:dark_ui::line);
   const int idx=observed?4-static_cast<int>(observed->current):-1;
   if(idx>=0&&idx<5){
    // Four measured-reference lines with dedicated vertical padding.
    RECT profile=r;profile.right=profile.left+px(154);
    dark_ui::profile_icon(dc,static_cast<int>((profile.left+profile.right)/2),static_cast<int>(r.top)+px(24),px(28),idx,dark_ui::blue,RGB(231,242,251));
    profile.top=r.top+px(43);profile.bottom=r.top+px(62);dark_ui::label(dc,current,hotkeys_model::names[idx],profile,DT_CENTER|DT_TOP|DT_SINGLELINE,dark_ui::blue);
    profile.top=r.top+px(63);profile.bottom=r.top+px(82);dark_ui::label(dc,current,L"Activo",profile,DT_CENTER|DT_TOP|DT_SINGLELINE,dark_ui::muted);
    const auto power=hotkeys_model::power_card_text(observed->current,observed->hid_ac,observed->windows_ac);
    RECT info{r.left+px(166),r.top+px(10),r.right-px(10),r.top+px(28)};
    constexpr UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;
    dark_ui::label(dc,current,power.source,info,flags,dark_ui::muted);
    info.top=r.top+px(29);info.bottom=r.top+px(47);dark_ui::label(dc,current,(power.reference.cpu[0]||power.reference.gpu[0])?L"Límites medidos · no en vivo":L"Límites no verificados",info,flags,dark_ui::muted);
    info.top=r.top+px(48);info.bottom=r.top+px(66);dark_ui::label(dc,current,power.reference.cpu[0]?power.reference.cpu.data():L"CPU: PL1/PL2 sin medir",info,flags,dark_ui::fg);
    info.top=r.top+px(67);info.bottom=r.top+px(85);dark_ui::label(dc,current,power.reference.gpu[0]?power.reference.gpu.data():L"GPU: límite sin medir",info,flags,dark_ui::fg);
   }else dark_ui::label(dc,current,L"—",r,DT_CENTER|DT_VCENTER|DT_SINGLELINE,dark_ui::muted);
   return true;
  }
  if(id>=tile&&id<tile+5){unsigned i=static_cast<unsigned>(id-tile);bool chosen=observed&&observed->current==hotkeys_model::from_tile(i),enabled=(d.itemState&ODS_DISABLED)==0;auto color=chosen?dark_ui::blue:enabled?dark_ui::fg:dark_ui::disabled;dark_ui::fill(dc,r,dark_ui::bg);dark_ui::rounded(dc,r,px(9),chosen?RGB(231,242,251):dark_ui::tab,chosen?dark_ui::outline:dark_ui::line);dark_ui::profile_icon(dc,(r.left+r.right)/2,r.top+px(15),px(23),static_cast<int>(i),color,chosen?RGB(231,242,251):dark_ui::tab);r.top+=px(26);dark_ui::label(dc,d.hwndItem,hotkeys_model::names[i],r,DT_CENTER|DT_VCENTER|DT_SINGLELINE,color);if(d.itemState&ODS_FOCUS){InflateRect(&r,-px(2),-px(1));DrawFocusRect(dc,&r);}return true;}
  if((id>=active&&id<=tray)||(id>=osd&&id<osd+5)){dark_ui::toggle(d,toggle_value(id));return true;}return false;
 }
 bool command(int id,int code){if(!shown)return false;if(id>=section_cycle&&id<=section_osd&&code==BN_CLICKED){bool open=!expanded[id-section_cycle];expanded.fill(false);expanded[id-section_cycle]=open;layout();InvalidateRect(parent,nullptr,TRUE);SendMessageW(parent,settings_panel::layout_changed_message,0,0);return true;}if(id<profile_card||id>action)return false;
  if(id==action&&code==CBN_SELCHANGE&&loaded){auto n=SendMessageW(action_combo,CB_GETCURSEL,0,0);if(n>=0&&n<=2){auto p=prefs;p.action=static_cast<unsigned>(n);persist(p);}return true;}
  if(code!=BN_CLICKED)return true;
  if(id>=tile&&id<tile+5&&observed&&!worker.joinable()){auto p=hotkeys_model::from_tile(id-tile);if(p!=observed->current&&(observed->available&predator::profile_bit(p)))start_work(p);return true;}
  if(id==active&&!transition&&loaded){bool ok=hotkeys_host::running()?hotkeys_host::stop():hotkeys_host::start();if(!ok){error(L"No se pudo cambiar el estado de PredatorHotkeys.");return true;}transition=SetTimer(parent,state_timer,5000,nullptr)!=0;sync();return true;}
  if(id==startup&&auto_start&&!worker.joinable()){start_work({},true,!*auto_start);return true;}
  if(!loaded)return true;auto p=prefs;
  if(id==tray)p.tray=!p.tray;else if(id>=cycle&&id<cycle+5){p.profiles^=predator::profile_bit(hotkeys_model::from_tile(id-cycle));if(!p.profiles){sync();return true;}}else if(id>=osd&&id<osd+5)p.osd^=1u<<(id-osd);else return true;persist(p);return true;
 }
 void refresh(){if(shown&&window_visible&&!IsIconic(parent))start_work();}
 void state_changed(){KillTimer(parent,state_timer);transition=false;if(shown)sync();}
 HANDLE worker_handle() noexcept{return worker.joinable()?worker.native_handle():nullptr;}
 void done(){if(!worker.joinable())return;worker.join();auto r=std::move(result);result={};if(r.did_profile)observed=r.profile;if(r.did_task)auto_start=r.task;if(r.changed)hotkeys_host::notify_profile(*r.changed);if(shown){sync();if(r.failed)error(L"No se pudo confirmar el ajuste solicitado.");}bool again=pending,task=task_pending;pending=task_pending=false;if(shown&&window_visible&&again&&!IsIconic(parent))start_work({},task);}
 void join_for_shutdown(){if(worker.joinable()){worker.join();if(result.changed)hotkeys_host::notify_profile(*result.changed);}result={};}
 void close(){notifications(false);KillTimer(parent,state_timer);transition=false;shown=false;pending=task_pending=false;}
};
}
