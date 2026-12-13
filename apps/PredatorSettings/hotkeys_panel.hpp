#pragma once
#include "hotkeys_host.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#include "ui_status.hpp"
#include "predator/profiles.hpp"
#include "predator/wmi.hpp"
#include <thread>
#include <vector>
#include <array>
#include <optional>
#include <stdexcept>
namespace hotkeys_panel {
inline constexpr int card_extra=hotkeys_model::layout::card_extra;
inline constexpr int profile_card=820, tile=821, cycle=826;
inline constexpr int eco_threshold_id=841;
inline constexpr GUID source_guid={0x5d3e9a59,0xe9d5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};
inline constexpr GUID percent_guid={0xa7ad8041,0xb45a,0x4cae,{0x87,0xa3,0xee,0xcb,0xb4,0x68,0xa9,0xe1}};
class Panel {
 HWND parent{},current{},eco_threshold{};
 std::array<HWND,5> tiles{},cycles{};std::vector<HWND> controls;
 HFONT font{},heading{},value_font{},battery_font{};int dpi=96,top=0;bool shown=false,loaded=false,window_visible=true;
 hotkeys_model::Preferences prefs{};std::optional<predator::ProfileStatus> observed;
 HPOWERNOTIFY source_notify{},percent_notify{};
 std::thread worker;bool pending=false;
 struct Result {std::optional<predator::ProfileStatus> profile;bool failed=false;std::optional<predator::Profile> changed;};Result result;
 int px(int n)const{return MulDiv(n,dpi,96);}
 HWND control(const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int ht,int id=0,bool bold=false){auto h=CreateWindowExW(0,cls,text,WS_CHILD|WS_CLIPSIBLINGS|dark_ui::style_for(cls,style),px(x),px(top+y),px(w),px(ht),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!h)throw std::runtime_error("Hotkeys control");SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(bold?heading:font),TRUE);dark_ui::attach(h,cls,style);controls.push_back(h);return h;}
 void enable(HWND h,bool v){if((IsWindowEnabled(h)!=FALSE)!=v)EnableWindow(h,v);InvalidateRect(h,nullptr,FALSE);}
 void error(const wchar_t* s){ui_status::show(parent,s);}
 void sync(){if(!parent)return;for(unsigned i=0;i<5;++i){auto p=hotkeys_model::from_tile(i);auto bit=predator::profile_bit(p);enable(tiles[i],observed&&(observed->available&bit)&&!worker.joinable());const auto checked=(prefs.profiles&bit)?BST_CHECKED:BST_UNCHECKED;if(SendMessageW(cycles[i],BM_GETCHECK,0,0)!=checked)SendMessageW(cycles[i],BM_SETCHECK,checked,0);const bool can_check=loaded&&prefs.profiles!=bit;if((IsWindowEnabled(cycles[i])!=FALSE)!=can_check)enable(cycles[i],can_check);}if(eco_threshold){if((IsWindowEnabled(eco_threshold)!=FALSE)!=loaded)EnableWindow(eco_threshold,loaded);if(SendMessageW(eco_threshold,CB_GETCURSEL,0,0)!=prefs.eco_threshold)SendMessageW(eco_threshold,CB_SETCURSEL,prefs.eco_threshold,0);}InvalidateRect(current,nullptr,FALSE);}
 void start_work(std::optional<predator::Profile> target={}){
  if(worker.joinable()){pending=true;return;}result={};
  worker=std::thread([this,target,previous=observed]{Result r;
   try{if(target){const bool changed=predator::set_profile(*target);r.profile=previous;if(r.profile){r.profile->current=*target;}if(changed)r.changed=*target;}else r.profile=predator::profile_status();}catch(...){if(target){r.failed=true;r.profile.reset();}}
   result=std::move(r);
  });sync();
 }
 void persist(hotkeys_model::Preferences p){try{hotkeys_host::save(p);prefs=p;}catch(...){error(L"No se pudieron guardar las preferencias de teclas especiales.");}sync();}
 void notifications(bool on){if(on){if(!source_notify)source_notify=RegisterPowerSettingNotification(parent,&source_guid,DEVICE_NOTIFY_WINDOW_HANDLE);if(!percent_notify)percent_notify=RegisterPowerSettingNotification(parent,&percent_guid,DEVICE_NOTIFY_WINDOW_HANDLE);}else{if(source_notify)UnregisterPowerSettingNotification(source_notify);if(percent_notify)UnregisterPowerSettingNotification(percent_notify);source_notify=percent_notify=nullptr;}}
public:
 ~Panel(){if(worker.joinable())worker.join();}
 void create(HWND h,HFONT f,HFONT title,HFONT values,HFONT battery,int d,int y){parent=h;font=f;heading=title;value_font=values;battery_font=battery;dpi=d;top=y;
  control(L"STATIC",L"Perfiles de rendimiento",0,16,8,586,19,0,true);
  current=control(L"BUTTON",L"Perfil actual",BS_OWNERDRAW,16,28,586,hotkeys_model::layout::card_height,profile_card);
  control(L"STATIC",L"Seleccionar perfil",0,16,98+card_extra,586,17);
  for(unsigned i=0;i<5;++i)tiles[i]=control(L"BUTTON",hotkeys_model::names[i],BS_OWNERDRAW|WS_TABSTOP,16+118*static_cast<int>(i),117+card_extra,114,60,tile+static_cast<int>(i));
  control(L"STATIC",L"Ciclo de perfiles",0,40,185+card_extra,562,23,0,true);
  for(unsigned i=0;i<5;++i)cycles[i]=control(L"BUTTON",hotkeys_model::names[i],BS_AUTOCHECKBOX|WS_TABSTOP,16+118*static_cast<int>(i),211+card_extra,114,24,cycle+static_cast<int>(i));
  control(L"STATIC",L"Eco automático (batería / USB-C PD)",0,16,247+card_extra,430,22);
  eco_threshold=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,476,242+card_extra,126,220,eco_threshold_id);
  for(unsigned i=0;i<=100;++i){auto label=i?std::to_wstring(i)+L" %":std::wstring(L"Desactivado");SendMessageW(eco_threshold,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));}

 }
 int height()const{return 278+card_extra;}
 void show(bool on){bool entering=on&&!shown;shown=on;for(auto h:controls)ShowWindow(h,on?SW_SHOW:SW_HIDE);notifications(on&&window_visible&&!IsIconic(parent));if(!on){pending=false;InvalidateRect(parent,nullptr,TRUE);return;}if(entering){try{prefs=hotkeys_host::load();loaded=true;}catch(...){loaded=false;}observed.reset();sync();start_work();}else sync();InvalidateRect(parent,nullptr,TRUE);}
 void visible(bool on){bool restored=on&&!window_visible;window_visible=on;notifications(shown&&on);if(shown&&restored)refresh();}
 void paint(HDC dc){if(!shown)return;dark_ui::IconCanvas c(dc,px(25),px(top+195+card_extra),px(16),dark_ui::fg,dark_ui::bg);dark_ui::action_glyph(c,dark_ui::ActionIcon::Repeat);}
 bool draw(const DRAWITEMSTRUCT& d){int id=static_cast<int>(d.CtlID);auto r=d.rcItem;auto dc=d.hDC;
  if(id==profile_card){
   dark_ui::fill(dc,r,dark_ui::bg);dark_ui::rounded(dc,r,px(9),observed?RGB(231,242,251):dark_ui::tab,observed?dark_ui::outline:dark_ui::line);
   const int idx=observed?4-static_cast<int>(observed->current):-1;
   if(idx>=0&&idx<5){
    const auto paper=RGB(231,242,251);constexpr UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;
    dark_ui::profile_icon(dc,r.left+px(26),r.top+px(23),px(36),idx,dark_ui::blue,paper);
    RECT name{r.left+px(51),r.top+px(5),r.left+px(215),r.top+px(23)};dark_ui::label(dc,current,hotkeys_model::names[idx],name,flags,dark_ui::blue);name.top+=px(18);name.bottom+=px(18);dark_ui::label(dc,current,L"Activo",name,flags,dark_ui::muted);
    const auto source=observed->source;{dark_ui::IconCanvas icon(dc,r.right-px(218),r.top+px(23),px(20),dark_ui::fg,paper);if(source==predator::PowerSource::Battery)dark_ui::action_glyph(icon,dark_ui::ActionIcon::Battery);else if(source==predator::PowerSource::UsbPd){icon.rounded(4,8,20,16,8);icon.line(12,16,12,22);icon.line(8,12,16,12);}else{icon.rounded(6,8,18,16,4);icon.line(9,3,9,8);icon.line(15,3,15,8);icon.line(12,16,12,22);}}
    RECT supply{r.right-px(203),r.top+px(7),r.right-px(98),r.top+px(39)};dark_ui::label(dc,current,predator::power_source_name(source),supply,flags,dark_ui::fg);
    {dark_ui::IconCanvas icon(dc,r.right-px(85),r.top+px(23),px(20),dark_ui::fg,paper);icon.rounded(2,6,20,18,4);icon.path({{20,10},{23,10},{23,14},{20,14}});if(observed->battery<=100){int x=4+static_cast<int>(observed->battery)*14/100;if(x>4)icon.solid({{4,8},{x,8},{x,16},{4,16}});}}
    auto bat=observed->battery<=100?std::to_wstring(observed->battery)+L" %":L"—";dark_ui::text_font(dc,battery_font,bat.c_str(),{r.right-px(69),r.top+px(6),r.right-px(5),r.top+px(39)},flags);
    dark_ui::fill(dc,{r.left+px(8),r.top+px(44),r.right-px(8),r.top+px(45)},RGB(189,212,229));
    std::array<std::wstring,3> vals{L"—",L"—",L"—"};const auto power=hotkeys_model::power_card(observed->current,source);
    if(power.pl1)vals[0]=std::to_wstring(*power.pl1)+L" W";if(power.pl2)vals[1]=std::to_wstring(*power.pl2)+L" W";
    if(power.gpu_min&&power.gpu_max){const auto lo=*power.gpu_min,hi=*power.gpu_max;if(lo==hi)vals[2]=std::to_wstring(static_cast<unsigned>(lo))+L" W";else{wchar_t range[48]{};std::swprintf(range,48,L"%.1f–%.1f W",lo,hi);vals[2]=range;}}
    const wchar_t* labels[]={L"CPU · PL1",L"CPU · PL2",L"GPU · límite ref."};for(int i=0;i<3;++i){int left=r.left+px(8+195*i);dark_ui::power_icon(dc,left+px(17),r.top+px(70),px(32),i,paper);RECT label{left+px(39),r.top+px(48),left+px(185),r.top+px(65)};dark_ui::label(dc,current,labels[i],label,flags,dark_ui::fg);label.top=r.top+px(65);label.bottom=r.bottom-px(2);dark_ui::text_font(dc,value_font,vals[i].c_str(),label,flags);}
   }else dark_ui::label(dc,current,L"—",r,DT_CENTER|DT_VCENTER|DT_SINGLELINE,dark_ui::muted);
   return true;
  }
  if(id>=tile&&id<tile+5){unsigned i=static_cast<unsigned>(id-tile);bool chosen=observed&&observed->current==hotkeys_model::from_tile(i),enabled=(d.itemState&ODS_DISABLED)==0;auto color=chosen?dark_ui::blue:enabled?dark_ui::fg:dark_ui::disabled;dark_ui::fill(dc,r,dark_ui::bg);dark_ui::rounded(dc,r,px(9),chosen?RGB(231,242,251):dark_ui::tab,(chosen||(d.itemState&ODS_FOCUS))?dark_ui::outline:dark_ui::line);dark_ui::profile_icon(dc,(r.left+r.right)/2,r.top+px(19),px(34),static_cast<int>(i),color,chosen?RGB(231,242,251):dark_ui::tab);r.top+=px(38);dark_ui::label(dc,d.hwndItem,hotkeys_model::names[i],r,DT_CENTER|DT_VCENTER|DT_SINGLELINE,color);return true;}
  return false;
 }
 bool command(int id,int code){if(!shown)return false;if(id==eco_threshold_id){if(code==CBN_SELENDOK&&loaded){auto n=SendMessageW(eco_threshold,CB_GETCURSEL,0,0);if(n>=0&&n<=100){auto p=prefs;p.eco_threshold=static_cast<unsigned>(n);persist(p);}}return true;}if(id<profile_card||id>=cycle+5)return false;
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
