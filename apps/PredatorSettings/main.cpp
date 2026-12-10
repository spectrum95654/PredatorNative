#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <atomic>
#include <cwchar>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>
#include <thread>
#include <optional>
#include <utility>
#include "rgb_preferences.hpp"
#include "rgb_queue.hpp"
#include "settings_panel.hpp"
#include "settings_model.hpp"
#include "dark_ui.hpp"
#include "cooling_panel.hpp"
#include "hotkeys_host.hpp"
#include "predator/activation.hpp"
#include "predator/lighting.hpp"
#include "predator/keyboard.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
using namespace predator;
namespace {
constexpr int TIMER_SWITCH=settings_panel::timer_switch_id, DEVICES=102;
constexpr UINT_PTR RGB_DEBOUNCE=1, BATTERY_DEBOUNCE=2, COOLING_TICK=3;
constexpr int MODULE=800, HOTKEY_START=810, HOTKEY_STOP=811;
// Power source and remaining-charge notifications, using documented Windows GUIDs.
constexpr GUID acdc_source={0x5d3e9a59,0xe9D5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};
constexpr GUID battery_percent={0xa7ad8041,0xb45a,0x4cae,{0x87,0xa3,0xee,0xcb,0xb4,0x68,0xa9,0xe1}};
constexpr int PICK_ZONE=310, PICK_AUX=320;
constexpr std::array<LedEffect,9> effects{LedEffect::Static,LedEffect::Breathing,LedEffect::Neon,LedEffect::OperatingMode,LedEffect::Wave,LedEffect::Shifting,LedEffect::Zoom,LedEffect::Meteor,LedEffect::Twinkling};
constexpr const wchar_t* effect_names[]={L"Estático",L"Respiración",L"Neón",L"Modo operativo (experimental)",L"Onda",L"Desplazamiento",L"Zoom",L"Meteoro",L"Destellos"};
struct Row { HWND effect{},brightness{},speed{},direction{},color{},picker{},brightness_value{},speed_value{}; int last_brightness=0,last_speed=1; LedColor dynamic_color{0,174,199}; };
struct Ui {
 Row keyboard{}; std::array<Row,2> aux{};
 std::array<HWND,4> zone_names{},zone_color{},zone_picker{};
 std::array<LedColor,6> committed_colors{};
 HWND rgb_divider{},effect_label{},timer{},direction_label{},devices{},aux_color_label{},brightness_label{},speed_label{};
 std::vector<HWND> rgb_controls; std::array<HWND,4> modules{}; std::vector<HWND> hotkey_controls; bool hardware_page=false,cooling_page=false,hotkeys_page=false,collect_rgb_controls=false;
 cooling_panel::Panel cooling; std::optional<cooling::Request> cooling_pending; bool cooling_initial=true; std::atomic<bool> cooling_sample{false}; SensorChannel next_channel=SensorChannel::CpuTemperature; Sensors cooling_readings{}; ULONGLONG cooling_due=0;
 int page=0; bool ready=false,updating=false,close_pending=false;
 rgb::EditQueue edits; unsigned failed_rgb=0;
 enum class Work {Idle,RGB,TimerRead,TimerWrite,CoolingRead,CoolingWrite}; Work work=Work::Idle;
 std::thread worker;
 struct WorkResult {HardwarePreferences saved; unsigned succeeded=0,failed=0; std::optional<unsigned> timer_observed; std::optional<FansState> fans; std::optional<SensorChannel> channel; std::optional<uint16_t> sensor; bool fans_read=false;} result;
 std::optional<unsigned> timer_state;
 HPOWERNOTIFY source_notify{},percent_notify{};
 HardwarePreferences saved, initial; HFONT font{},heading{}; int dpi=96; std::filesystem::path file;
 bool busy() const noexcept {return work!=Work::Idle||settings_panel::busy();}
} ui;
struct UiUpdate {bool old=ui.updating;UiUpdate(){ui.updating=true;}~UiUpdate(){ui.updating=old;}};
struct Handle { HANDLE h=nullptr; ~Handle(){if(h)CloseHandle(h);} };
std::filesystem::path config_path(){DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);if(!n)throw std::runtime_error("LOCALAPPDATA unavailable");std::wstring s(n,L'\0');DWORD got=GetEnvironmentVariableW(L"LOCALAPPDATA",s.data(),n);if(!got||got>=n)throw std::runtime_error("LOCALAPPDATA unavailable");s.resize(got);return std::filesystem::path(s)/L"PredatorNative"/L"RGB"/L"settings.ini";}

// Same global hardware mutex as the existing libraries; nested acquisition is recursive on Windows.
void apply_lights(const HardwarePreferences& p){auto c=rgb::canonical_rgb(p);if(c.lights.empty())return;ComSession com;set_lights(c.lights);}
int restore(const std::filesystem::path& file){try{OperationLock lock;if(!std::filesystem::exists(file))return 0;apply_lights(rgb::load_rgb_preferences(file));return 0;}catch(...){return 2;}}
int px(int n){return MulDiv(n,ui.dpi,96);}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0,DWORD ex=0){auto hnd=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(h),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!hnd)throw std::runtime_error("Cannot create control");SendMessageW(hnd,WM_SETFONT,reinterpret_cast<WPARAM>(ui.font),TRUE);dark_ui::attach(hnd,cls,style);if(ui.collect_rgb_controls)ui.rgb_controls.push_back(hnd);return hnd;}
void add(HWND c,const wchar_t* s){SendMessageW(c,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));}
void select(HWND c,int n){SendMessageW(c,CB_SETCURSEL,n,0);}
int selected(HWND c){return static_cast<int>(SendMessageW(c,CB_GETCURSEL,0,0));}
void set_num(HWND h,unsigned n){SetWindowTextW(h,std::to_wstring(n).c_str());}
std::wstring text(HWND h){int n=GetWindowTextLengthW(h);if(n<0||n>64)throw std::invalid_argument("Input too long");std::wstring s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
LedColor color(HWND h){auto c=rgb::parse_hex_color(text(h));if(!c)throw std::invalid_argument("Color must be RRGGBB (6 hex digits)");return *c;}
void set_color(HWND h,LedColor c){wchar_t b[7]{};swprintf_s(b,L"%02X%02X%02X",unsigned(c.r),unsigned(c.g),unsigned(c.b));SetWindowTextW(h,b);}
void visible(HWND h,bool yes){if(h)ShowWindow(h,yes?SW_SHOW:SW_HIDE);}
int slider_pos(HWND h){return static_cast<int>(SendMessageW(h,TBM_GETPOS,0,0));}
void slider_set(HWND h,unsigned n){SendMessageW(h,TBM_SETPOS,TRUE,n);}
void slider_range(HWND h,unsigned lo,unsigned hi){SendMessageW(h,TBM_SETRANGEMIN,FALSE,lo);SendMessageW(h,TBM_SETRANGEMAX,TRUE,hi);SendMessageW(h,TBM_SETTICFREQ,1,0);SendMessageW(h,TBM_SETPAGESIZE,0,1);}
Row& current_row(){return ui.page==0?ui.keyboard:ui.aux[ui.page-1];}
void row_values(Row& r){UiUpdate update;int e=selected(r.effect);r.last_brightness=slider_pos(r.brightness);r.last_speed=slider_pos(r.speed);if(e==3)SetWindowTextW(r.brightness_value,L"—");else set_num(r.brightness_value,static_cast<unsigned>(r.last_brightness));if(e==0||e==3)SetWindowTextW(r.speed_value,L"—");else set_num(r.speed_value,static_cast<unsigned>(r.last_speed));}
void sync_row(Row& r){
 UiUpdate update;
 int e=selected(r.effect);bool enabled=true,dyn=e>0&&e!=3;
 bool wave=e>=0&&e<static_cast<int>(effects.size())&&rgb::has_direction(effects[e]);bool stat=e==0;
 EnableWindow(r.effect,enabled);EnableWindow(r.speed,enabled&&dyn);if(r.direction)EnableWindow(r.direction,enabled&&wave);
 EnableWindow(r.brightness,enabled&&e!=3);EnableWindow(r.brightness_value,enabled&&e!=3);EnableWindow(r.speed_value,enabled&&dyn);if(r.color)EnableWindow(r.color,enabled&&stat);if(r.picker)EnableWindow(r.picker,enabled&&stat);
 // Inactive parameters are neutralized only in the report. Keep the editor's values in memory when changing effects.
 row_values(r);
}
void sync_keyboard(){UiUpdate update;auto& r=ui.keyboard;sync_row(r);bool stat=selected(r.effect)==0;
 for(size_t i=0;i<4;++i){EnableWindow(ui.zone_color[i],stat);EnableWindow(ui.zone_picker[i],stat);}
}
void timer_display();
void fit_window(HWND h){
 const int effect=selected(current_row().effect);
 const int height=px(ui.hotkeys_page?settings::layout::panel_top+186:ui.cooling_page?settings::layout::panel_top+ui.cooling.height():settings::layout::client_height(ui.hardware_page,effect==0,effect==4,settings_panel::battery_expanded()));
 RECT client{},window{};if(!GetClientRect(h,&client)||!GetWindowRect(h,&window))return;
 if(client.bottom-client.top==height)return;
 const int outer_height=height+(window.bottom-window.top)-(client.bottom-client.top);
 int top=window.top;MONITORINFO monitor{sizeof(MONITORINFO)};
 if(GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor)){
  // Keep the window on the current work area where the content fits.
  const int last=monitor.rcWork.bottom-outer_height;
  if(top>last)top=last;if(top<monitor.rcWork.top)top=monitor.rcWork.top;
 }
 SetWindowPos(h,nullptr,window.left,top,window.right-window.left,outer_height,SWP_NOZORDER|SWP_NOACTIVATE);
}
void page_display(){
 auto show_row=[](Row& r,bool show){for(auto h:{r.effect,r.brightness,r.speed,r.brightness_value,r.speed_value})visible(h,show);visible(r.direction,show&&selected(r.effect)==4);visible(r.color,show&&(&r!=&ui.keyboard)&&selected(r.effect)==0);visible(r.picker,show&&(&r!=&ui.keyboard)&&selected(r.effect)==0);};
 show_row(ui.keyboard,ui.page==0);for(int i=0;i<2;++i)show_row(ui.aux[i],ui.page==i+1);
 auto& r=current_row();bool stat=selected(r.effect)==0;bool zones=ui.page==0&&stat;
 visible(ui.direction_label,selected(r.effect)==4);visible(ui.aux_color_label,ui.page!=0&&stat);visible(ui.rgb_divider,stat);
 auto move=[&](HWND c,int x,int y,int w,int ht){if(c)SetWindowPos(c,nullptr,px(x),px(y+settings::layout::rgb_offset),px(w),px(ht),SWP_NOZORDER|SWP_NOACTIVATE);};
 const int width=488;move(r.effect,16,129,width,250);move(r.speed,16,181,width-58,28);move(r.speed_value,16+width-48,181,48,25);move(r.brightness,16,231,width-58,28);move(r.brightness_value,16+width-48,231,48,25);move(r.direction,16,307,width,110);
 SetWindowTextW(ui.speed_label,ui.page==0?L"Velocidad (1–9)":L"Velocidad (1–5)");
 for(size_t i=0;i<4;++i){visible(ui.zone_names[i],zones);visible(ui.zone_color[i],zones);visible(ui.zone_picker[i],zones);}
 fit_window(GetParent(ui.devices));
 InvalidateRect(GetParent(ui.devices),nullptr,TRUE);
}
void populate_row(Row& r,const LedSettings& l,const HardwarePreferences& p){for(size_t j=0;j<effects.size();++j)if(l.effect==effects[j])select(r.effect,static_cast<int>(j));slider_set(r.brightness,rgb::editor_brightness(p,l));slider_set(r.speed,l.speed?l.speed:1);if(r.direction)select(r.direction,static_cast<int>(l.direction));if(r.color)set_color(r.color,l.color);if(l.effect!=LedEffect::Static&&l.effect!=LedEffect::OperatingMode)r.dynamic_color=l.color;}
void populate(const HardwarePreferences& p){UiUpdate update;auto z=rgb::expand(p);for(size_t i=0;i<z.size();++i)ui.committed_colors[i]=z[i].light.color;size_t first=0;for(size_t i=0;i<4;++i)if(z[i].enabled){first=i;break;}for(size_t i=0;i<4;++i)if(z[i].enabled&&z[i].light.effect!=LedEffect::Static){first=i;break;}populate_row(ui.keyboard,z[first].light,p);for(size_t i=0;i<4;++i)set_color(ui.zone_color[i],z[i].light.color);sync_keyboard();for(size_t i=0;i<2;++i){populate_row(ui.aux[i],z[i+4].light,p);sync_row(ui.aux[i]);}}
LedSettings read_row(const Row& r,LedTarget target,unsigned mask,LedColor static_color){int e=selected(r.effect);if(e<0||e>=static_cast<int>(effects.size()))throw std::invalid_argument("Invalid effect");if(rgb::has_direction(effects[e])&&selected(r.direction)<0)throw std::invalid_argument("Invalid direction");return {target,mask,effects[e],e==3?0u:static_cast<unsigned>(slider_pos(r.brightness)),e==0||e==3?0u:static_cast<unsigned>(slider_pos(r.speed)),rgb::has_direction(effects[e])?static_cast<unsigned>(selected(r.direction)):0u,e==3?LedColor{0,0,0}:e!=0?r.dynamic_color:static_color};}
LedTarget target_for_page(int page){return page==0?LedTarget::Keyboard:page==1?LedTarget::Button:LedTarget::Lid;}
HardwarePreferences collect_ui(int page){auto z=rgb::empty_zones();if(page==0){auto l=read_row(ui.keyboard,LedTarget::Keyboard,15,{0,0,0});for(size_t i=0;i<4;++i){z[i].enabled=true;z[i].light=l;z[i].light.mask=1u<<i;if(l.effect==LedEffect::Static)z[i].light.color=ui.committed_colors[i];}}if(page>0){auto i=static_cast<size_t>(page-1);z[i+4].enabled=true;z[i+4].light=read_row(ui.aux[i],target_for_page(page),1,ui.committed_colors[i+4]);}auto p=rgb::collect(z,{});const auto& row=page==0?ui.keyboard:ui.aux[page-1];if(selected(row.effect)==3)p.rgb_brightness[static_cast<size_t>(page)]=static_cast<unsigned>(slider_pos(row.brightness));return p;}
void rgb_title(HWND h){SetWindowTextW(h,ui.failed_rgb?L"PredatorSettings — RGB sin guardar":L"PredatorSettings");}
void timer_display();
void arm_rgb(HWND h){
 KillTimer(h,RGB_DEBOUNCE);
 if(ui.busy()||ui.close_pending||!ui.edits.pending())return;
 auto delay=ui.edits.remaining(GetTickCount64());
 if(!SetTimer(h,RGB_DEBOUNCE,delay?delay:1,nullptr))throw std::runtime_error("RGB debounce timer failed");
}
void queue_rgb(HWND h,int page){if(!ui.ready||ui.updating||ui.close_pending||page<0)return;if(ui.edits.mark(static_cast<unsigned>(page),GetTickCount64()))arm_rgb(h);}
// UI thread snapshots all requested device settings. A one-shot worker owns COM,
// HID; the UI never waits on the hardware mutex during edits.
void flush_rgb(HWND h,bool force=false){
 KillTimer(h,RGB_DEBOUNCE);if(ui.busy())return;
 const auto pending=ui.edits.take(GetTickCount64(),force);
 if(!pending){arm_rgb(h);return;}
 std::array<std::optional<HardwarePreferences>,3> desired;
 unsigned submitted=0;
 for(int page=0;page<3;++page){const unsigned bit=1u<<page;if(!(pending&bit))continue;
  try{auto p=collect_ui(page);if(!(ui.failed_rgb&bit)&&rgb::same_target(ui.saved,p,target_for_page(page)))continue;desired[page]=std::move(p);submitted|=bit;}
  catch(...){ui.failed_rgb|=bit;}
 }
 if(!submitted){rgb_title(h);return;}
 auto saved=ui.saved;
 ui.work=Ui::Work::RGB;timer_display();settings_panel::set_available(false);
 try{ui.worker=std::thread([saved=std::move(saved),desired=std::move(desired),submitted]() mutable {
  Ui::WorkResult result;result.saved=std::move(saved);
  try{
  for(int page=0;page<3;++page){const unsigned bit=1u<<page;if(!(submitted&bit))continue;
   try{auto next=rgb::replace_target(result.saved,*desired[page],target_for_page(page));
    OperationLock lock;
    apply_lights(*desired[page]);result.saved=std::move(next);
    result.succeeded|=bit;
   }catch(...){result.failed|=bit;}
  }
  }catch(...){result.failed|=submitted&~result.succeeded;}ui.result=std::move(result);
 });}catch(...){ui.work=Ui::Work::Idle;ui.failed_rgb|=submitted;timer_display();settings_panel::set_available(!ui.close_pending);rgb_title(h);throw;}
}
int color_index(HWND edit){if(!edit)return -1;for(int i=0;i<4;++i)if(ui.zone_color[i]==edit)return i;for(int i=0;i<2;++i)if(ui.aux[i].color==edit)return i+4;return -1;}
int color_page(int index){return index<4?0:index-3;}
void commit_color(HWND h,HWND edit,bool finish){
 int index=color_index(edit);if(index<0||!ui.ready||ui.updating||ui.close_pending||!IsWindowEnabled(edit))return;
 auto picker=index<4?ui.zone_picker[index]:ui.aux[index-4].picker;
 if(picker)InvalidateRect(picker,nullptr,TRUE);
 auto parsed=rgb::parse_hex_color(text(edit));if(!parsed){if(finish){UiUpdate update;set_color(edit,ui.committed_colors[index]);if(picker)InvalidateRect(picker,nullptr,TRUE);}return;}const auto next=*parsed;
 auto& previous=ui.committed_colors[index];
 if(!rgb::same_color(previous,next)){previous=next;queue_rgb(h,color_page(index));}
 // On focus loss normalize only a complete value; no new hardware request.
 if(finish){UiUpdate update;set_color(edit,next);}
}
int slider_page(HWND slider){if(!slider)return -1;if(slider==ui.keyboard.speed||slider==ui.keyboard.brightness)return 0;for(int i=0;i<2;++i)if(slider==ui.aux[i].speed||slider==ui.aux[i].brightness)return i+1;return -1;}
// Numeric fields commit on Enter or focus loss, never while digits are incomplete.
// Programmatic slider updates do not queue writes through EN_CHANGE.
int numeric_page(HWND edit){if(!edit)return -1;for(int page=0;page<3;++page){auto& r=page==0?ui.keyboard:ui.aux[page-1];if(edit==r.speed_value||edit==r.brightness_value)return page;}return -1;}
void commit_number(HWND h,HWND edit){int page=numeric_page(edit);if(page<0||!ui.ready||ui.updating||!IsWindowEnabled(edit)||ui.close_pending)return;
 auto& r=page==0?ui.keyboard:ui.aux[page-1];bool speed=edit==r.speed_value;auto slider=speed?r.speed:r.brightness;
 auto old=static_cast<unsigned>(slider_pos(slider));auto next=rgb::parse_slider_value(text(edit),speed?1u:0u,speed?rgb::speed_max(target_for_page(page)):100u);
 if(!next){UiUpdate update;set_num(edit,old);return;}
 if(text(edit)!=std::to_wstring(*next)){UiUpdate update;set_num(edit,*next);}if(*next!=old){slider_set(slider,*next);if(speed)r.last_speed=static_cast<int>(*next);else r.last_brightness=static_cast<int>(*next);queue_rgb(h,page);}
}
// The native Windows color dialog is created only when requested. Cancel never changes the field.
void choose_color(HWND parent,HWND edit){
 static COLORREF custom[16]{};
 LedColor initial{255,255,255};try{initial=color(edit);}catch(const std::invalid_argument&){}
 CHOOSECOLORW cc{};cc.lStructSize=sizeof(cc);cc.hwndOwner=parent;cc.rgbResult=RGB(initial.r,initial.g,initial.b);cc.lpCustColors=custom;cc.Flags=CC_RGBINIT|CC_FULLOPEN;
 if(ChooseColorW(&cc)){set_color(edit,{GetRValue(cc.rgbResult),GetGValue(cc.rgbResult),GetBValue(cc.rgbResult)});int index=color_index(edit);if(index>=0&&(ui.failed_rgb&(1u<<color_page(index))))queue_rgb(parent,color_page(index));}
 else if(auto error=CommDlgExtendedError())throw std::runtime_error("Color dialog error: "+std::to_string(error));
}
void title_font(HWND h){SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(ui.heading),TRUE);}
void make_row(HWND h,Row& r,int id,bool keyboard){
 r.effect=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,16,157,244,250,id);
 for(size_t j=0;j<(keyboard?9u:4u);++j)add(r.effect,effect_names[j]);
 r.speed=control(h,TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,16,211,194,33,400+id);
 slider_range(r.speed,1,rgb::speed_max(keyboard?LedTarget::Keyboard:LedTarget::Button));
 r.speed_value=control(h,L"EDIT",L"",ES_NUMBER|ES_CENTER|ES_AUTOHSCROLL|WS_TABSTOP,214,211,46,24,0,WS_EX_CLIENTEDGE);
 SendMessageW(r.speed_value,EM_SETLIMITTEXT,3,0);
 r.brightness=control(h,TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,16,266,194,28,500+id);
 slider_range(r.brightness,0,100);SendMessageW(r.brightness,TBM_SETPAGESIZE,0,10);
 r.brightness_value=control(h,L"EDIT",L"",ES_NUMBER|ES_CENTER|ES_AUTOHSCROLL|WS_TABSTOP,214,266,46,24,0,WS_EX_CLIENTEDGE);
 SendMessageW(r.brightness_value,EM_SETLIMITTEXT,3,0);
 if(keyboard){r.direction=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,16,317,244,110);add(r.direction,L"Izquierda");add(r.direction,L"Derecha");}
 else {r.color=control(h,L"EDIT",L"",ES_UPPERCASE|WS_TABSTOP|ES_CENTER,16,337,118,25,0,WS_EX_CLIENTEDGE);
  r.picker=control(h,L"BUTTON",L"Elegir color",BS_OWNERDRAW|WS_TABSTOP,16,303,118,32,PICK_AUX+id-201);SendMessageW(r.color,EM_SETLIMITTEXT,6,0);}

}
void draw_color(const DRAWITEMSTRUCT& d,HWND edit){
 auto dc=d.hDC;int state=SaveDC(dc);RECT rc=d.rcItem;FillRect(dc,&rc,dark_ui::brush());
 const int index=color_index(edit);LedColor c=index>=0?ui.committed_colors[index]:LedColor{255,255,255};
 dark_ui::rounded(dc,rc,px(8),RGB(c.r,c.g,c.b),(d.itemState&ODS_FOCUS)?dark_ui::outline:dark_ui::line);if(state)RestoreDC(dc,state);
}
void timer_display(){
 const auto value=rgb::timer_switch_value(ui.timer_state,false);
 SetWindowTextW(ui.timer,value?(*value?L"Activado":L"Desactivado"):L"");visible(ui.timer,ui.hardware_page&&value.has_value());EnableWindow(ui.timer,value.has_value()&&!ui.busy()&&!ui.close_pending);if(ui.timer)InvalidateRect(ui.timer,nullptr,TRUE);
}
void sync_settings(){settings_panel::set_available(!ui.busy()&&!ui.close_pending);}
void start_timer(HWND h,std::optional<unsigned> requested){
 if(ui.busy()||ui.close_pending)return;
 auto saved=ui.saved;
 KillTimer(h,RGB_DEBOUNCE);ui.work=requested?Ui::Work::TimerWrite:Ui::Work::TimerRead;timer_display();sync_settings();
 try{ui.worker=std::thread([saved=std::move(saved),requested]() mutable {
  Ui::WorkResult result;result.saved=std::move(saved);
  try{ComSession com;OperationLock lock;
   if(requested){try{set_keyboard_timeout(*requested);result.timer_observed=*requested;}catch(...){result.timer_observed=read_keyboard().timeout;}}
   else result.timer_observed=read_keyboard().timeout;
  }catch(...){}ui.result=std::move(result);
 });}catch(...){ui.work=Ui::Work::Idle;timer_display();sync_settings();arm_rgb(h);throw;}
}
bool cooling_visible(HWND h){return ui.ready&&IsWindowVisible(h)&&cooling::monitor(ui.cooling_page,IsIconic(h)!=FALSE,ui.close_pending);}
void stop_cooling(HWND h){ui.cooling_sample.store(false,std::memory_order_release);KillTimer(h,COOLING_TICK);ui.cooling_due=0;ui.cooling_initial=true;ui.next_channel=SensorChannel::CpuTemperature;}
void arm_cooling(HWND h,UINT delay=0){KillTimer(h,COOLING_TICK);ui.cooling_due=0;if(cooling_visible(h)){const UINT ms=delay?delay:settings_panel::cooling_interval_ms();ui.cooling_due=GetTickCount64()+ms;if(!SetTimer(h,COOLING_TICK,ms,nullptr))ui.cooling_due=0;}}
void cooling_enable(bool blocked){ui.cooling.enable(blocked);}
void start_cooling(HWND h,std::optional<cooling::Request> request,bool full){
 if(ui.busy()||(!request&&!cooling_visible(h)))return;KillTimer(h,COOLING_TICK);ui.cooling_due=0;KillTimer(h,RGB_DEBOUNCE);
 ui.cooling_sample.store(cooling_visible(h),std::memory_order_release);
 ui.work=request?Ui::Work::CoolingWrite:Ui::Work::CoolingRead;cooling_enable(request.has_value()||full);sync_settings();timer_display();
 const auto channel=ui.next_channel;
 try{ui.worker=std::thread([request,full,channel]{Ui::WorkResult result;result.fans_read=request.has_value()||full;
  try{ComSession com;OperationLock lock;
   if(!request&&!sensor_read_allowed(&ui.cooling_sample)){result.fans_read=false;ui.result=std::move(result);return;}
   if(request){try{if(!cooling::valid(*request))throw std::invalid_argument("Invalid fan request");auto old=read_fans();if(!cooling::recognized(old.behavior)||(request->expected&&old.behavior!=request->expected))throw std::runtime_error("Fan behavior changed");
    if(request->mode==cooling::Mode::Auto)set_fans(FanMode::Auto);
    else if(request->mode==cooling::Mode::Maximum){if(old.behavior!=0x82){if(old.behavior!=0x41)set_fans(FanMode::Auto);set_fans(FanMode::MaxBoth);}}
    else {
     const auto mask=request->mask;const auto target=cooling::manual_behavior(mask);
     const auto channel=mask==1?ManualFan::Cpu:mask==2?ManualFan::Gpu:ManualFan::Both;
     if(request->channel>=0&&(old.behavior!=target||!cooling::percent(old.cpu_percent)||!cooling::percent(old.gpu_percent)))throw std::runtime_error("Manual mode no longer confirmed");
     const unsigned c=request->channel==0?request->cpu:cooling::percent(old.cpu_percent)?old.cpu_percent:request->cpu;
     const unsigned g=request->channel==1?request->gpu:cooling::percent(old.gpu_percent)?old.gpu_percent:request->gpu;
     if(old.behavior!=target&&old.behavior!=0x41)set_fans(FanMode::Auto);
     set_manual_fans(channel,c,g);
    }
   }catch(...){}}
   if(result.fans_read){try{result.fans=read_fans();}catch(...){}}
   if(!request&&!full&&sensor_read_allowed(&ui.cooling_sample)){result.channel=channel;try{result.sensor=read_sensor(channel,&ui.cooling_sample);}catch(...){}}
  }catch(...){}ui.result=std::move(result);
 });}catch(...){ui.work=Ui::Work::Idle;cooling_enable(false);sync_settings();timer_display();arm_rgb(h);arm_cooling(h);throw;}
}
void pump_cooling(HWND h){
 if(ui.busy())return;
 if(ui.cooling_pending){auto request=*ui.cooling_pending;ui.cooling_pending.reset();start_cooling(h,request,true);return;}
 if(cooling_visible(h)){const bool full=ui.cooling_initial;ui.cooling_initial=false;if(full){ui.cooling_readings={};ui.cooling.readings(ui.cooling_readings);}start_cooling(h,{},full);}
}
void queue_cooling(HWND h,std::optional<cooling::Request> r){if(!r||!cooling::valid(*r)||!cooling_visible(h)||ui.cooling_pending)return;ui.cooling_pending=r;cooling_enable(true);if(!ui.busy())pump_cooling(h);}
void draw_module(const DRAWITEMSTRUCT& d){int i=static_cast<int>(d.CtlID)-MODULE;bool active=i==(ui.hotkeys_page?3:ui.hardware_page?2:ui.cooling_page?1:0);auto rc=d.rcItem;dark_ui::fill(d.hDC,rc,dark_ui::bg);dark_ui::rounded(d.hDC,rc,px(9),active?RGB(231,242,251):dark_ui::tab,active?dark_ui::outline:dark_ui::line);dark_ui::module_icon(d.hDC,(rc.left+rc.right)/2,rc.top+px(17),px(19),i);wchar_t text[64]{};GetWindowTextW(d.hwndItem,text,64);rc.top+=px(29);dark_ui::label(d.hDC,d.hwndItem,text,rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(d.itemState&ODS_FOCUS){InflateRect(&rc,-px(3),-px(2));DrawFocusRect(d.hDC,&rc);}}
// Only the normal close path writes preferences, after all workers and queued edits.
void finish_close(HWND h){
 if(ui.cooling_pending&&!ui.busy()){pump_cooling(h);if(ui.busy())return;}
 flush_rgb(h,true);if(ui.busy())return;
 {OperationLock lock;rgb::save_rgb_on_close(ui.file,ui.initial,ui.saved);}
 DestroyWindow(h);
}
void finish_work(HWND h){
 if(!ui.worker.joinable())return;
 ui.worker.join();auto work=ui.work;auto result=std::move(ui.result);ui.work=Ui::Work::Idle;
 if(work==Ui::Work::CoolingRead||work==Ui::Work::CoolingWrite){
  if(result.fans_read&&(work==Ui::Work::CoolingWrite||sensor_read_allowed(&ui.cooling_sample)))ui.cooling.observe(result.fans,work==Ui::Work::CoolingWrite);if(cooling_visible(h)&&sensor_read_allowed(&ui.cooling_sample)&&result.channel){update_sensor(ui.cooling_readings,*result.channel,result.sensor);ui.next_channel=next_sensor(*result.channel);ui.cooling.readings(ui.cooling_readings);}ui.cooling_sample.store(false,std::memory_order_release);cooling_enable(ui.cooling_pending.has_value());if(cooling_visible(h))fit_window(h);
 }else ui.saved=std::move(result.saved);
 if(work==Ui::Work::RGB){ui.failed_rgb=(ui.failed_rgb&~result.succeeded)|result.failed;rgb_title(h);}
 else if(work==Ui::Work::TimerRead||work==Ui::Work::TimerWrite)ui.timer_state=result.timer_observed;
 timer_display();
 if(ui.close_pending){finish_close(h);}else {sync_settings();arm_rgb(h);if(ui.cooling_pending&&!ui.busy())pump_cooling(h);else arm_cooling(h);}
}
void draw_timer(const DRAWITEMSTRUCT& d){
 auto dc=d.hDC;int dc_state=SaveDC(dc);auto rc=d.rcItem;FillRect(dc,&rc,dark_ui::brush());
 const auto value=rgb::timer_switch_value(ui.timer_state,false);
 if(!value){if(dc_state)RestoreDC(dc,dc_state);return;}
 bool on=*value;bool disabled=(d.itemState&ODS_DISABLED)!=0;
 COLORREF bg=on&&!disabled&&ui.timer_state?dark_ui::blue:dark_ui::line;
 SetDCBrushColor(dc,bg);auto old=SelectObject(dc,GetStockObject(DC_BRUSH));auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
 int x=rc.left+px(4),y=rc.top+px(5),w=px(36),ht=px(20);
 RoundRect(dc,x,y,x+w,y+ht,ht,ht);SetDCBrushColor(dc,dark_ui::white);int k=on?x+w-px(16):x+px(4);Ellipse(dc,k,y+px(4),k+px(12),y+px(16));SelectObject(dc,old);SelectObject(dc,pen);
 if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&d.rcItem);if(dc_state)RestoreDC(dc,dc_state);
}
void make_ui(HWND h){
 ui.font=CreateFontW(-px(12),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 ui.heading=CreateFontW(-px(13),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 if(!ui.font||!ui.heading)throw std::runtime_error("Cannot create font");
 title_font(control(h,L"STATIC",L"PredatorSettings V0.5.31 PHN16-73",0,16,10,382,24));
 control(h,L"STATIC",L"By Abel Elias Ledo Amachi",0,16,36,382,18);
 control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,61,488,2);
 const wchar_t* modules[]={L"PredatorRGB",L"PredatorCooling",L"Sistema",L"PredatorHotkeys"};
 for(int i=0;i<4;++i)ui.modules[i]=control(h,L"BUTTON",modules[i],BS_OWNERDRAW|WS_TABSTOP,16+123*i,69,119,54,MODULE+i);
 ui.collect_rgb_controls=true;
 ui.devices=control(h,WC_TABCONTROLW,L"",WS_TABSTOP|WS_CLIPSIBLINGS|TCS_FIXEDWIDTH,16,129,488,34,DEVICES);
 for(auto n:{L"Teclado",L"Botón de perfiles",L"Logotipo exterior"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(n);if(TabCtrl_InsertItem(ui.devices,TabCtrl_GetItemCount(ui.devices),&item)==-1)throw std::runtime_error("Cannot create device tab");}
 TabCtrl_SetCurSel(ui.devices,0);TabCtrl_SetItemSize(ui.devices,px(160),px(30));
 ui.collect_rgb_controls=true;
 ui.rgb_divider=control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,273,488,2);
 ui.effect_label=control(h,L"STATIC",L"Efecto",0,16,109,244,18);
 ui.speed_label=control(h,L"STATIC",L"Velocidad",0,16,161,244,18);
 ui.brightness_label=control(h,L"STATIC",L"Brillo (%)",0,16,211,244,18);
 ui.direction_label=control(h,L"STATIC",L"Dirección",0,16,286,244,18);
 make_row(h,ui.keyboard,200,true);
 make_row(h,ui.aux[0],201,false);
 make_row(h,ui.aux[1],202,false);
 ui.aux_color_label=control(h,L"STATIC",L"Color",0,16,281,218,20);
 const wchar_t* names[]={L"Zona 01",L"Zona 02",L"Zona 03",L"Zona 04"};
 for(size_t i=0;i<4;++i){int x=16+static_cast<int>(i)*123;
  ui.zone_names[i]=control(h,L"STATIC",names[i],0,x,281,118,20);
  ui.zone_picker[i]=control(h,L"BUTTON",L"Elegir color",BS_OWNERDRAW|WS_TABSTOP,x,303,118,32,PICK_ZONE+static_cast<int>(i));
  ui.zone_color[i]=control(h,L"EDIT",L"",ES_UPPERCASE|WS_TABSTOP|ES_CENTER,x,337,118,25,0,WS_EX_CLIENTEDGE);
  SendMessageW(ui.zone_color[i],EM_SETLIMITTEXT,6,0);
 }
 // Timer belongs to System, not any RGB page.
 ui.collect_rgb_controls=false;
 for(auto c:ui.rgb_controls){if(c==ui.devices)continue;RECT r{};GetWindowRect(c,&r);POINT pt{r.left,r.top};ScreenToClient(h,&pt);SetWindowPos(c,nullptr,pt.x,pt.y+px(settings::layout::rgb_offset),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);}
 ui.cooling.create(h,ui.font,ui.dpi);
 auto hot=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int ht,int id=0){auto c=control(h,cls,text,style,x,settings::layout::panel_top+y,w,ht,id);ui.hotkey_controls.push_back(c);visible(c,false);};
 hot(L"STATIC",L"Escucha de teclas especiales",0,16,7,488,20);
 hot(L"BUTTON",L"Iniciar escucha",BS_OWNERDRAW|WS_TABSTOP,16,34,238,30,HOTKEY_START);
 hot(L"BUTTON",L"Detener escucha",BS_OWNERDRAW|WS_TABSTOP,266,34,238,30,HOTKEY_STOP);
 hot(L"STATIC",L"Botón Predator: abrir PredatorSettings",0,16,78,488,20);
 hot(L"STATIC",L"Botón de perfiles: alternar perfiles compatibles",0,16,101,488,20);
 hot(L"STATIC",L"OSD: perfiles, Caps, Num, micrófono y panel táctil",0,16,124,488,20);
 hot(L"STATIC",L"La escucha continúa al cerrar la ventana.",0,16,149,488,20);
 auto panel=settings_panel::create(h,ui.font,ui.dpi);
 control(panel,L"STATIC",L"Apagar teclado tras 30 s de inactividad",0,16,settings::layout::timer_y,410,24);
 ui.timer=control(panel,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,456,settings::layout::timer_y-5,48,30,TIMER_SWITCH);
 visible(ui.timer,false);EnableWindow(ui.timer,FALSE);
 {OperationLock lock;ui.saved=rgb::load_rgb_preferences(ui.file);ui.initial=ui.saved;populate(ui.saved);}
 page_display();
 ui.ready=true;
 // Start verification before showing the parent window; its worker is asynchronous.
 try{start_timer(h,{});}catch(...){timer_display();sync_settings();}
}
bool battery_visible() noexcept {return ui.ready&&!ui.close_pending&&ui.hardware_page&&!IsIconic(GetParent(ui.modules[0]))&&settings_panel::battery_expanded();}
void stop_battery_events(HWND h){
 KillTimer(h,BATTERY_DEBOUNCE);
 if(ui.source_notify){UnregisterPowerSettingNotification(ui.source_notify);ui.source_notify=nullptr;}
 if(ui.percent_notify){UnregisterPowerSettingNotification(ui.percent_notify);ui.percent_notify=nullptr;}
}
void sync_battery_events(HWND h){
 if(!battery_visible()){stop_battery_events(h);return;}
 if(!ui.source_notify)ui.source_notify=RegisterPowerSettingNotification(h,&acdc_source,DEVICE_NOTIFY_WINDOW_HANDLE);
 if(!ui.percent_notify)ui.percent_notify=RegisterPowerSettingNotification(h,&battery_percent,DEVICE_NOTIFY_WINDOW_HANDLE);
}
void show_page(HWND h,int module,int page){
 commit_number(h,GetFocus());commit_color(h,GetFocus(),true);queue_cooling(h,ui.cooling.request_speed(GetFocus(),true,true));
 const bool entering_cooling=module==1&&!ui.cooling_page;
 if(module!=1)stop_cooling(h);
 {UiUpdate update;ui.hardware_page=module==2;ui.cooling_page=module==1;ui.hotkeys_page=module==3;
  for(auto child:ui.hotkey_controls)visible(child,ui.hotkeys_page);
  settings_panel::show(ui.hardware_page&&!IsIconic(h));ui.cooling.show(ui.cooling_page);
  for(auto child:ui.rgb_controls)visible(child,module==0);
  if(module==0){ui.page=page;page_display();}else fit_window(h);
  for(auto c:ui.modules)InvalidateRect(c,nullptr,FALSE);
 }
 sync_battery_events(h);timer_display();
 if(entering_cooling){ui.cooling_initial=true;ui.cooling.observe({});ui.cooling_readings={};ui.cooling.readings(ui.cooling_readings);cooling_enable(true);arm_cooling(h,1);}else if(!ui.cooling_page)stop_cooling(h);
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){try{switch(msg){
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);
 case WM_CREATE:make_ui(h);return 0;
 case WM_SIZE:if(ui.ready){if(w==SIZE_MINIMIZED){stop_cooling(h);if(ui.hardware_page)settings_panel::show(false);stop_battery_events(h);}else{if(ui.hardware_page){settings_panel::show(true);sync_battery_events(h);}if(ui.cooling_page&&IsIconic(h)==FALSE&&ui.cooling_initial){arm_cooling(h);}}}break;
 case WM_SHOWWINDOW:if(ui.ready){if(!w)stop_cooling(h);else if(ui.cooling_page)arm_cooling(h);}break;
 case WM_POWERBROADCAST:{
  bool refresh=w==PBT_APMPOWERSTATUSCHANGE||w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND;
  if(w==PBT_POWERSETTINGCHANGE&&l){const auto* data=reinterpret_cast<const POWERBROADCAST_SETTING*>(l);
   refresh=IsEqualGUID(data->PowerSetting,acdc_source)||IsEqualGUID(data->PowerSetting,battery_percent);}
  if(refresh&&battery_visible()){
   // One shot: give the battery driver time to publish the changed state.
   if(!SetTimer(h,BATTERY_DEBOUNCE,500,nullptr))settings_panel::refresh_battery();
  }
  return TRUE;
 }
 case settings_panel::layout_changed_message:if(ui.hardware_page)fit_window(h);sync_battery_events(h);return 0;
 case settings_panel::work_started_message:KillTimer(h,RGB_DEBOUNCE);timer_display();return 0;
 case WM_TIMER:if(w==COOLING_TICK){if(!ui.cooling_due)return 0;const auto now=GetTickCount64();if(now<ui.cooling_due)return 0;KillTimer(h,COOLING_TICK);ui.cooling_due=0;if(cooling_visible(h)){if(ui.busy()||ui.edits.pending())arm_cooling(h);else pump_cooling(h);}return 0;}if(w==RGB_DEBOUNCE){flush_rgb(h);return 0;}
  if(w==BATTERY_DEBOUNCE){KillTimer(h,BATTERY_DEBOUNCE);if(battery_visible())settings_panel::refresh_battery();return 0;}break;
 case WM_NOTIFY:{if(!ui.ready||ui.updating||ui.close_pending)break;auto header=reinterpret_cast<NMHDR*>(l);if(header&&header->hwndFrom==ui.devices&&header->code==TCN_SELCHANGE){int page=TabCtrl_GetCurSel(ui.devices);if(page>=0&&page<3)show_page(h,0,page);return 0;}if(header&&header->hwndFrom==ui.cooling.modes&&header->code==TCN_SELCHANGE){queue_cooling(h,ui.cooling.request_mode());return 0;}break;}
 case WM_HSCROLL:{auto slider=reinterpret_cast<HWND>(l);if(slider==ui.cooling.sliders[0]||slider==ui.cooling.sliders[1]){const auto code=LOWORD(w);queue_cooling(h,ui.cooling.request_speed(slider,false,code!=TB_THUMBTRACK));return 0;}int page=slider_page(slider);if(ui.ready&&!ui.updating&&!ui.close_pending&&page>=0&&IsWindowEnabled(slider)){auto& r=page==0?ui.keyboard:ui.aux[page-1];bool speed=slider==r.speed;auto& last=speed?r.last_speed:r.last_brightness;int next=slider_pos(slider);if(next!=last){last=next;set_num(speed?r.speed_value:r.brightness_value,static_cast<unsigned>(next));queue_rgb(h,page);}}return 0;}
 case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);if(d.CtlType==ODT_COMBOBOX){dark_ui::draw_combo_item(d);return TRUE;}int id=static_cast<int>(d.CtlID);if(id>=MODULE&&id<MODULE+4){draw_module(d);return TRUE;}if(id==HOTKEY_START||id==HOTKEY_STOP){auto r=d.rcItem;dark_ui::fill(d.hDC,r,dark_ui::bg);dark_ui::rounded(d.hDC,r,px(9),dark_ui::tab,(d.itemState&ODS_FOCUS)?dark_ui::outline:dark_ui::line);wchar_t label[64]{};GetWindowTextW(d.hwndItem,label,64);dark_ui::label(d.hDC,d.hwndItem,label,r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);return TRUE;}if(id==TIMER_SWITCH){draw_timer(d);return TRUE;}if(id>=PICK_ZONE&&id<PICK_ZONE+4){draw_color(d,ui.zone_color[id-PICK_ZONE]);return TRUE;}if(id>=PICK_AUX&&id<PICK_AUX+2){draw_color(d,ui.aux[id-PICK_AUX].color);return TRUE;}break;}
 case WM_CLOSE:if(ui.close_pending)return 0;commit_number(h,GetFocus());commit_color(h,GetFocus(),true);queue_cooling(h,ui.cooling.request_speed(GetFocus(),true,true));ui.close_pending=true;stop_cooling(h);settings_panel::begin_close();stop_battery_events(h);KillTimer(h,RGB_DEBOUNCE);EnableWindow(h,FALSE);finish_close(h);return 0;
 case WM_COMMAND:{int id=LOWORD(w);auto code=HIWORD(w);auto source=reinterpret_cast<HWND>(l);
  if(!ui.ready||ui.updating||ui.close_pending)return 0;
  if(code==EN_KILLFOCUS){if(ui.cooling.index(source)>=0){queue_cooling(h,ui.cooling.request_speed(source,true,true));return 0;}if(numeric_page(source)>=0)commit_number(h,source);else commit_color(h,source,true);return 0;}
  if(code==EN_CHANGE){commit_color(h,source,false);return 0;}
  if(id==200&&code==CBN_SELCHANGE){sync_keyboard();page_display();queue_rgb(h,0);return 0;}
  if(id>=201&&id<=202&&code==CBN_SELCHANGE){sync_row(ui.aux[id-201]);page_display();queue_rgb(h,id-200);return 0;}
  if(code==CBN_SELCHANGE&&source==ui.keyboard.direction){queue_rgb(h,0);return 0;}
  if(code==BN_CLICKED){if(ui.hotkeys_page&&id==HOTKEY_START){if(!hotkeys_host::start())MessageBoxW(h,L"No se pudo iniciar PredatorHotkeys.",L"PredatorSettings",MB_OK|MB_ICONWARNING);return 0;}if(ui.hotkeys_page&&id==HOTKEY_STOP){hotkeys_host::stop();return 0;}if(id>=cooling_panel::auto_id&&id<cooling_panel::auto_id+2&&source==ui.cooling.autos[id-cooling_panel::auto_id]){queue_cooling(h,ui.cooling.request_auto(id-cooling_panel::auto_id));return 0;}if(id>=MODULE&&id<MODULE+4){show_page(h,id-MODULE,ui.page);return 0;}if(id>=PICK_ZONE&&id<PICK_ZONE+4){choose_color(h,ui.zone_color[id-PICK_ZONE]);return 0;}if(id>=PICK_AUX&&id<PICK_AUX+2){choose_color(h,ui.aux[id-PICK_AUX].color);return 0;}}
  if(id==TIMER_SWITCH&&code==BN_CLICKED&&source==ui.timer&&ui.hardware_page&&!ui.busy()){if(auto requested=rgb::timer_switch_request(ui.timer_state,false))start_timer(h,requested);return 0;}break;}
 case WM_DESTROY:stop_cooling(h);ui.ready=false;ui.close_pending=true;stop_battery_events(h);KillTimer(h,RGB_DEBOUNCE);if(ui.worker.joinable())ui.worker.join();settings_panel::join();PostQuitMessage(0);return 0;
 }}catch(const std::exception&){if(msg==WM_CREATE)return -1;if(ui.close_pending){ui.close_pending=false;settings_panel::cancel_close();EnableWindow(h,TRUE);timer_display();sync_battery_events(h);sync_settings();}SetWindowTextW(h,L"PredatorSettings — operación sin guardar");return 0;}return DefWindowProcW(h,msg,w,l);}
int gui(HINSTANCE inst){Handle gate{CreateMutexW(nullptr,FALSE,L"Local\\PredatorSettings_GUI_PHN16_73")};if(!gate.h)throw std::runtime_error("Cannot create instance gate");if(GetLastError()==ERROR_ALREADY_EXISTS){if(auto h=FindWindowW(L"PredatorSettings.Native",nullptr))predator::restore_window(h);return 0;}ui.dpi=static_cast<int>(GetDpiForSystem());WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=dark_ui::brush();wc.lpszClassName=L"PredatorSettings.Native";if(!RegisterClassW(&wc))throw std::runtime_error("RegisterClass failed");RECT rect{0,0,px(settings::layout::width),px(settings::layout::client_height(false,true))};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;AdjustWindowRectEx(&rect,style,FALSE,0);HWND h=CreateWindowExW(0,wc.lpszClassName,L"PredatorSettings",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,inst,nullptr);if(!h){if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);return 2;}
 const BOOL dark=FALSE; (void)DwmSetWindowAttribute(h,20,&dark,sizeof(dark));
 const COLORREF caption=dark_ui::field,caption_text=dark_ui::fg; (void)DwmSetWindowAttribute(h,35,&caption,sizeof(caption)); (void)DwmSetWindowAttribute(h,36,&caption_text,sizeof(caption_text));
 const DWM_WINDOW_CORNER_PREFERENCE corner=DWMWCP_ROUND;
 (void)DwmSetWindowAttribute(h,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
 ShowWindow(h,SW_SHOW);MSG m{};int exit_code=0;
 // Wait for either a native thread to finish or a window message. No polling
 // and no posted completion; results are read only after join.
 for(;;){const bool rgb_worker=ui.worker.joinable();HANDLE handle=rgb_worker?ui.worker.native_handle():settings_panel::worker_handle();DWORD count=handle?1u:0u;
  auto wait=MsgWaitForMultipleObjectsEx(count,handle?&handle:nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  if(count&&wait==WAIT_OBJECT_0){try{if(rgb_worker)finish_work(h);else{settings_panel::finish();timer_display();if(ui.close_pending){finish_close(h);}else{sync_settings();arm_rgb(h);if(ui.cooling_pending&&!ui.busy())pump_cooling(h);else arm_cooling(h);}}}catch(const std::exception&){ui.close_pending=false;settings_panel::cancel_close();EnableWindow(h,TRUE);timer_display();sync_battery_events(h);sync_settings();SetWindowTextW(h,L"PredatorSettings — operación sin guardar");}continue;}
  if(wait!=WAIT_OBJECT_0+count){exit_code=2;break;}
  if(!PeekMessageW(&m,nullptr,0,0,PM_REMOVE))continue;
  if(m.message==WM_QUIT){exit_code=static_cast<int>(m.wParam);break;}
  if(m.message==WM_KEYDOWN&&m.wParam==VK_RETURN&&ui.cooling.index(m.hwnd)>=0){queue_cooling(h,ui.cooling.request_speed(m.hwnd,true,true));continue;}
  if(m.message==WM_KEYDOWN&&m.wParam==VK_RETURN&&(numeric_page(m.hwnd)>=0||color_index(m.hwnd)>=0)){
   try{if(numeric_page(m.hwnd)>=0)commit_number(h,m.hwnd);else commit_color(h,m.hwnd,true);}catch(const std::exception&){SetWindowTextW(h,L"PredatorSettings — operación sin guardar");}continue;
  }
  if(!IsDialogMessageW(h,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
 }
 if(ui.worker.joinable())ui.worker.join();settings_panel::join();if(IsWindow(h))DestroyWindow(h);if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);return exit_code;}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int){try{int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(!args)return 2;std::wstring mode=argc==2?args[1]:L"";bool valid=argc==1||(argc==2&&(mode==L"--restore"||mode==L"--hotkeys"||mode==L"--stop-hotkeys"));LocalFree(args);if(!valid)return 2;SetProcessDPIAware();if(mode==L"--hotkeys")return hotkeys_host::run(inst);if(mode==L"--stop-hotkeys")return hotkeys_host::stop()?0:2;ui.file=config_path();if(mode==L"--restore")return restore(ui.file);INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_STANDARD_CLASSES|ICC_BAR_CLASSES|ICC_TAB_CLASSES};InitCommonControlsEx(&icc);return gui(inst);}catch(...){return 2;}}
