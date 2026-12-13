#pragma once
#include "hotkeys_host.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#include "ui_status.hpp"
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
inline constexpr int profile_card=820, tile=821, cycle=826;
inline constexpr int section_cycle=840, eco_threshold_id=841;
inline constexpr GUID source_guid={0x5d3e9a59,0xe9d5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};
inline constexpr GUID percent_guid={0xa7ad8041,0xb45a,0x4cae,{0x87,0xa3,0xee,0xcb,0xb4,0x68,0xa9,0xe1}};
class Panel {
 HWND parent{},current{},eco_threshold{};
 std::array<HWND,5> tiles{},cycles{};std::vector<HWND> controls;std::array<std::vector<HWND>,1> sections;std::array<HWND,1> headers{};std::array<bool,1> expanded{};std::map<HWND,POINT> base_positions;int section=-1;
 HFONT font{},heading{};int dpi=96,top=0;bool shown=false,loaded=false,window_visible=true;
 hotkeys_model::Preferences prefs{};std::optional<predator::ProfileStatus> observed;
 HPOWERNOTIFY source_notify{},percent_notify{};
 std::thread worker;bool pending=false;
 struct Result {std::optional<predator::ProfileStatus> profile;bool failed=false;std::optional<predator::Profile> changed;};Result result;
 int px(int n)const{return MulDiv(n,dpi,96);}
 HWND control(const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int ht,int id=0,bool bold=false){auto h=CreateWindowExW(0,cls,text,WS_CHILD|WS_CLIPSIBLINGS|dark_ui::style_for(cls,style),px(x),px(top+y),px(w),px(ht),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!h)throw std::runtime_error("Hotkeys control");SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(bold?heading:font),TRUE);dark_ui::attach(h,cls,style);controls.push_back(h);if(section>=0)sections[section].push_back(h);return h;}
 void enable(HWND h,bool v){EnableWindow(h,v);InvalidateRect(h,nullptr,FALSE);}
 void error(const wchar_t* s){ui_status::show(parent,s);}
 void sync(){if(!parent)return;for(unsigned i=0;i<5;++i){auto p=hotkeys_model::from_tile(i);auto bit=predator::profile_bit(p);enable(tiles[i],observed&&(observed->available&bit)&&!worker.joinable());const auto checked=(prefs.profiles&bit)?BST_CHECKED:BST_UNCHECKED;if(SendMessageW(cycles[i],BM_GETCHECK,0,0)!=checked)SendMessageW(cycles[i],BM_SETCHECK,checked,0);const bool can_check=loaded&&prefs.profiles!=bit;if((IsWindowEnabled(cycles[i])!=FALSE)!=can_check)enable(cycles[i],can_check);}if(eco_threshold){EnableWindow(eco_threshold,loaded);SendMessageW(eco_threshold,CB_SETCURSEL,prefs.eco_threshold,0);}InvalidateRect(current,nullptr,FALSE);}
 void start_work(std::optional<predator::Profile> target={}){
  if(worker.joinable()){pending=true;return;}result={};
  worker=std::thread([this,target,previous=observed]{Result r;
   try{if(target){const bool changed=predator::set_profile(*target);r.profile=previous;if(r.profile){r.profile->current=*target;}if(changed)r.changed=*target;}else r.profile=predator::profile_status();}catch(...){if(target){r.failed=true;r.profile.reset();}}
   result=std::move(r);
  });sync();
 }
 void persist(hotkeys_model::Preferences p){try{hotkeys_host::save(p);prefs=p;}catch(...){error(L"No se pudieron guardar las preferencias de teclas especiales.");}sync();}
 void notifications(bool on){if(on){if(!source_notify)source_notify=RegisterPowerSettingNotification(parent,&source_guid,DEVICE_NOTIFY_WINDOW_HANDLE);if(!percent_notify)percent_notify=RegisterPowerSettingNotification(parent,&percent_guid,DEVICE_NOTIFY_WINDOW_HANDLE);}else{if(source_notify)UnregisterPowerSettingNotification(source_notify);if(percent_notify)UnregisterPowerSettingNotification(percent_notify);source_notify=percent_notify=nullptr;}}
 void frame(HDC dc,int y,int ht){int saved=SaveDC(dc);SelectObject(dc,GetStockObject(NULL_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,dark_ui::line);RoundRect(dc,px(16),px(top+y),px(504),px(top+y+ht),px(9),px(9));RestoreDC(dc,saved);}
public:
 ~Panel(){if(worker.joinable())worker.join();}
 void create(HWND h,HFONT f,HFONT title,int d,int y){parent=h;font=f;heading=title;dpi=d;top=y;
  control(L"STATIC",L"Perfiles de rendimiento",0,29,8,460,19,0,true);
  current=control(L"BUTTON",L"Perfil actual",BS_OWNERDRAW,29,28,462,hotkeys_model::layout::card_height,profile_card);
  control(L"STATIC",L"Seleccionar perfil",0,29,98+card_extra,460,17);
  for(unsigned i=0;i<5;++i)tiles[i]=control(L"BUTTON",hotkeys_model::names[i],BS_OWNERDRAW|WS_TABSTOP,29+93*static_cast<int>(i),117+card_extra,90,60,tile+static_cast<int>(i));
  headers[0]=control(L"BUTTON",L"Ciclo de perfiles ▾",WS_TABSTOP,16,185+card_extra,488,30,section_cycle,true);dark_ui::action_button(headers[0],dark_ui::ActionIcon::Repeat);
  section=0;for(unsigned i=0;i<5;++i)cycles[i]=control(L"BUTTON",hotkeys_model::names[i],BS_AUTOCHECKBOX|WS_TABSTOP,29+154*static_cast<int>(i%3),220+card_extra+26*static_cast<int>(i/3),150,24,cycle+static_cast<int>(i));
  control(L"STATIC",L"Perfiles incluidos al pulsar el botón físico.",0,29,276+card_extra,462,19);
  control(L"STATIC",L"Eco automático (batería / USB-C PD)",0,29,300+card_extra,335,22);
  eco_threshold=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,365,296+card_extra,126,220,eco_threshold_id);
  for(unsigned i=0;i<=100;++i){auto label=i?std::to_wstring(i)+L" %":std::wstring(L"Desactivado");SendMessageW(eco_threshold,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));}
  section=-1;
  layout();
 }
 int height()const{return 223+card_extra+(expanded[0]?114:0);}
 void layout(){SetWindowTextW(headers[0],expanded[0]?L"Ciclo de perfiles ▴":L"Ciclo de perfiles ▾");for(auto c:sections[0]){base_positions[c]={};ShowWindow(c,shown&&expanded[0]?SW_SHOW:SW_HIDE);}}
 void show(bool on){bool entering=on&&!shown;shown=on;for(auto h:controls)if(!base_positions.count(h))ShowWindow(h,on?SW_SHOW:SW_HIDE);layout();notifications(on&&window_visible&&!IsIconic(parent));if(!on){pending=false;InvalidateRect(parent,nullptr,TRUE);return;}if(entering){try{prefs=hotkeys_host::load();loaded=true;}catch(...){loaded=false;}observed.reset();sync();start_work();}else sync();InvalidateRect(parent,nullptr,TRUE);}
 void visible(bool on){bool restored=on&&!window_visible;window_visible=on;notifications(shown&&on);if(shown&&restored)refresh();}
 void paint(HDC dc){if(!shown)return;frame(dc,2,178+card_extra);}
 bool draw(const DRAWITEMSTRUCT& d){int id=static_cast<int>(d.CtlID);auto r=d.rcItem;auto dc=d.hDC;
  if(id==profile_card){
   dark_ui::fill(dc,r,dark_ui::bg);dark_ui::rounded(dc,r,px(9),observed?RGB(231,242,251):dark_ui::tab,observed?dark_ui::outline:dark_ui::line);
   const int idx=observed?4-static_cast<int>(observed->current):-1;
   if(idx>=0&&idx<5){
    // Three reference lines, vertically centered in the existing card.
    RECT profile=r;profile.right=profile.left+px(154);
    dark_ui::profile_icon(dc,static_cast<int>((profile.left+profile.right)/2),static_cast<int>(r.top)+px(24),px(28),idx,dark_ui::blue,RGB(231,242,251));
    profile.top=r.top+px(43);profile.bottom=r.top+px(62);dark_ui::label(dc,current,hotkeys_model::names[idx],profile,DT_CENTER|DT_TOP|DT_SINGLELINE,dark_ui::blue);
    profile.top=r.top+px(63);profile.bottom=r.top+px(82);dark_ui::label(dc,current,L"Activo",profile,DT_CENTER|DT_TOP|DT_SINGLELINE,dark_ui::muted);
    const auto power=hotkeys_model::power_card_text(observed->current,observed->source);
    RECT info{r.left+px(166),r.top+px(19),r.right-px(10),r.top+px(37)};
    constexpr UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;
    auto source=std::wstring(power.source);if(observed->battery<=100)source+=L" · "+std::to_wstring(observed->battery)+L" %";dark_ui::label(dc,current,source.c_str(),info,flags,dark_ui::muted);
    info.top=r.top+px(39);info.bottom=r.top+px(57);dark_ui::label(dc,current,power.reference.cpu[0]?power.reference.cpu.data():L"CPU: PL1/PL2 sin medir",info,flags,dark_ui::fg);
    info.top=r.top+px(59);info.bottom=r.top+px(77);dark_ui::label(dc,current,power.reference.gpu[0]?power.reference.gpu.data():L"GPU: límite sin medir",info,flags,dark_ui::fg);
   }else dark_ui::label(dc,current,L"—",r,DT_CENTER|DT_VCENTER|DT_SINGLELINE,dark_ui::muted);
   return true;
  }
  if(id>=tile&&id<tile+5){unsigned i=static_cast<unsigned>(id-tile);bool chosen=observed&&observed->current==hotkeys_model::from_tile(i),enabled=(d.itemState&ODS_DISABLED)==0;auto color=chosen?dark_ui::blue:enabled?dark_ui::fg:dark_ui::disabled;dark_ui::fill(dc,r,dark_ui::bg);dark_ui::rounded(dc,r,px(9),chosen?RGB(231,242,251):dark_ui::tab,(chosen||(d.itemState&ODS_FOCUS))?dark_ui::outline:dark_ui::line);dark_ui::profile_icon(dc,(r.left+r.right)/2,r.top+px(19),px(28),static_cast<int>(i),color,chosen?RGB(231,242,251):dark_ui::tab);r.top+=px(34);dark_ui::label(dc,d.hwndItem,hotkeys_model::names[i],r,DT_CENTER|DT_VCENTER|DT_SINGLELINE,color);return true;}
  return false;
 }
 bool command(int id,int code){if(!shown)return false;if(id==section_cycle&&code==BN_CLICKED){expanded[0]=!expanded[0];layout();InvalidateRect(parent,nullptr,TRUE);SendMessageW(parent,settings_panel::layout_changed_message,0,0);return true;}if(id==eco_threshold_id){if(code==CBN_SELENDOK&&loaded){auto n=SendMessageW(eco_threshold,CB_GETCURSEL,0,0);if(n>=0&&n<=100){auto p=prefs;p.eco_threshold=static_cast<unsigned>(n);persist(p);}}return true;}if(id<profile_card||id>=cycle+5)return false;
  if(code!=BN_CLICKED)return true;
  if(id>=tile&&id<tile+5&&observed&&!worker.joinable()){auto p=hotkeys_model::from_tile(id-tile);if(p!=observed->current&&(observed->available&predator::profile_bit(p)))start_work(p);return true;}
  if(!loaded)return true;auto p=prefs;
  if(id>=cycle&&id<cycle+5){p.profiles^=predator::profile_bit(hotkeys_model::from_tile(id-cycle));if(!p.profiles){sync();return true;}persist(p);}return true;
 }
 void refresh(){if(shown&&window_visible&&!IsIconic(parent))start_work();}
 void state_changed(){if(shown)sync();}
 HANDLE worker_handle() noexcept{return worker.joinable()?worker.native_handle():nullptr;}
 void done(){if(!worker.joinable())return;worker.join();auto r=std::move(result);result={};observed=r.profile;if(r.changed)hotkeys_host::notify_profile(*r.changed);if(shown){sync();if(r.failed)error(L"No se pudo confirmar el ajuste solicitado.");}bool again=pending;pending=false;if(shown&&window_visible&&again&&!IsIconic(parent))start_work();}
 void join_for_shutdown(){if(worker.joinable()){worker.join();if(result.changed)hotkeys_host::notify_profile(*result.changed);}result={};}
 void close(){notifications(false);shown=false;pending=false;}
};
}
