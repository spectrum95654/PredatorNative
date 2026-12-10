#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <thread>
#include <optional>
#include <sstream>
#include <utility>
#include "rgb_preferences.hpp"
#include "rgb_queue.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#include "predator/lighting.hpp"
#include "predator/keyboard.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
using namespace predator;
namespace {
constexpr int TIMER_SWITCH=settings_panel::timer_switch_id, DEVICES=102, SYSTEM_PAGE=103;
constexpr UINT_PTR RGB_DEBOUNCE=1;
constexpr int PICK_ZONE=310, PICK_AUX=320;
constexpr std::array<LedEffect,9> effects{LedEffect::Static,LedEffect::Breathing,LedEffect::Neon,LedEffect::OperatingMode,LedEffect::Wave,LedEffect::Shifting,LedEffect::Zoom,LedEffect::Meteor,LedEffect::Twinkling};
constexpr const wchar_t* effect_names[]={L"Estático",L"Respiración",L"Neón",L"Modo operativo (experimental)",L"Onda",L"Desplazamiento",L"Zoom",L"Meteoro",L"Destellos"};
struct Row { HWND enabled{},effect{},brightness{},speed{},direction{},color{},picker{},brightness_value{},speed_value{}; int last_brightness=0,last_speed=1; LedColor dynamic_color{0,174,199}; };
struct Ui {
 Row keyboard{}; std::array<Row,2> aux{};
 std::array<HWND,4> zone_enabled{},zone_color{},zone_picker{};
 std::array<LedColor,6> committed_colors{};
 HWND rgb_divider{},effect_label{},timer{},timer_status{},system_button{},system_title{},direction_label{},zone_label{},devices{},color_hint{},aux_color_label{},brightness_label{},speed_label{};
 std::vector<HWND> rgb_controls; bool hardware_page=false,collect_rgb_controls=false;
 int page=0; bool ready=false,updating=false,close_pending=false;
 rgb::EditQueue edits; unsigned failed_rgb=0;
 enum class Work {Idle,RGB,TimerRead,TimerWrite}; Work work=Work::Idle;
 std::thread worker;
 struct WorkResult {HardwarePreferences saved; unsigned succeeded=0,failed=0; std::optional<unsigned> timer_observed;} result;
 std::optional<unsigned> timer_state;
 HardwarePreferences saved, initial; HFONT font{},heading{}; int dpi=96; std::filesystem::path file;
 bool busy() const noexcept {return work!=Work::Idle||settings_panel::busy();}
} ui;
struct UiUpdate {bool old=ui.updating;UiUpdate(){ui.updating=true;}~UiUpdate(){ui.updating=old;}};
struct Handle { HANDLE h=nullptr; ~Handle(){if(h)CloseHandle(h);} };
std::filesystem::path config_path(){DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);if(!n)throw std::runtime_error("LOCALAPPDATA unavailable");std::wstring s(n,L'\0');DWORD got=GetEnvironmentVariableW(L"LOCALAPPDATA",s.data(),n);if(!got||got>=n)throw std::runtime_error("LOCALAPPDATA unavailable");s.resize(got);return std::filesystem::path(s)/L"PredatorNative"/L"RGB"/L"settings.ini";}
void log_result(const std::filesystem::path& p,const std::string& message,const wchar_t* logname=L"last_restore.log") noexcept {try{std::filesystem::create_directories(p.parent_path());SYSTEMTIME t{};GetLocalTime(&t);std::ofstream f(p.parent_path()/logname,std::ios::trunc);f<<t.wYear<<'-'<<t.wMonth<<'-'<<t.wDay<<' '<<t.wHour<<':'<<t.wMinute<<':'<<t.wSecond<<' '<<message<<'\n';}catch(...){}}
// Same global hardware mutex as the existing libraries; nested acquisition is recursive on Windows.
void apply_lights(const HardwarePreferences& p){auto c=rgb::canonical_rgb(p);if(c.lights.empty())return;ComSession com;set_lights(c.lights);}
int restore(const std::filesystem::path& file){try{OperationLock lock;if(!std::filesystem::exists(file))return 0;auto p=rgb::load_rgb_preferences(file);apply_lights(p);log_result(file,"RGB: OK (no color readback)");return 0;}catch(const std::exception& e){log_result(file,std::string("RGB ERROR (may be partial): ")+e.what());return 2;}catch(...){log_result(file,"ERROR: unknown failure");return 2;}}
int px(int n){return MulDiv(n,ui.dpi,96);}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0,DWORD ex=0){auto hnd=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(h),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!hnd)throw std::runtime_error("Cannot create control");SendMessageW(hnd,WM_SETFONT,reinterpret_cast<WPARAM>(ui.font),TRUE);dark_ui::attach(hnd,cls,style);if(ui.collect_rgb_controls)ui.rgb_controls.push_back(hnd);return hnd;}
void add(HWND c,const wchar_t* s){SendMessageW(c,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));}
void select(HWND c,int n){SendMessageW(c,CB_SETCURSEL,n,0);}
int selected(HWND c){return static_cast<int>(SendMessageW(c,CB_GETCURSEL,0,0));}
void set_num(HWND h,unsigned n){SetWindowTextW(h,std::to_wstring(n).c_str());}
std::wstring text(HWND h){int n=GetWindowTextLengthW(h);if(n<0||n>64)throw std::invalid_argument("Input too long");std::wstring s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
LedColor color(HWND h){auto c=rgb::parse_hex_color(text(h));if(!c)throw std::invalid_argument("Color must be RRGGBB (6 hex digits)");return *c;}
void set_color(HWND h,LedColor c){wchar_t b[7]{};swprintf_s(b,L"%02X%02X%02X",unsigned(c.r),unsigned(c.g),unsigned(c.b));SetWindowTextW(h,b);}
bool checked(HWND h){return SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;}
void check(HWND h,bool on){SendMessageW(h,BM_SETCHECK,on?BST_CHECKED:BST_UNCHECKED,0);}
void visible(HWND h,bool yes){if(h)ShowWindow(h,yes?SW_SHOW:SW_HIDE);}
int slider_pos(HWND h){return static_cast<int>(SendMessageW(h,TBM_GETPOS,0,0));}
void slider_set(HWND h,unsigned n){SendMessageW(h,TBM_SETPOS,TRUE,n);}
void slider_range(HWND h,unsigned lo,unsigned hi){SendMessageW(h,TBM_SETRANGEMIN,FALSE,lo);SendMessageW(h,TBM_SETRANGEMAX,TRUE,hi);SendMessageW(h,TBM_SETTICFREQ,1,0);SendMessageW(h,TBM_SETPAGESIZE,0,1);}
Row& current_row(){return ui.page==0?ui.keyboard:ui.aux[ui.page-1];}
void row_values(Row& r){UiUpdate update;int e=selected(r.effect);r.last_brightness=slider_pos(r.brightness);r.last_speed=slider_pos(r.speed);if(e==3)SetWindowTextW(r.brightness_value,L"—");else set_num(r.brightness_value,static_cast<unsigned>(r.last_brightness));if(e==0||e==3)SetWindowTextW(r.speed_value,L"—");else set_num(r.speed_value,static_cast<unsigned>(r.last_speed));}
void sync_row(Row& r){
 UiUpdate update;
 int e=selected(r.effect);bool enabled=checked(r.enabled),dyn=e>0&&e!=3;
 bool wave=e>=0&&e<static_cast<int>(effects.size())&&rgb::has_direction(effects[e]);bool stat=e==0;
 EnableWindow(r.effect,enabled);EnableWindow(r.speed,enabled&&dyn);if(r.direction)EnableWindow(r.direction,enabled&&wave);
 EnableWindow(r.brightness,enabled&&e!=3);EnableWindow(r.brightness_value,enabled&&e!=3);EnableWindow(r.speed_value,enabled&&dyn);if(r.color)EnableWindow(r.color,enabled&&stat);if(r.picker)EnableWindow(r.picker,enabled&&stat);
 // Inactive parameters are neutralized only in the report. Keep the editor's values in memory when changing effects.
 row_values(r);
}
void sync_keyboard(){UiUpdate update;auto& r=ui.keyboard;sync_row(r);bool stat=selected(r.effect)==0;
 for(size_t i=0;i<4;++i){bool active=checked(r.enabled)&&stat&&checked(ui.zone_enabled[i]);EnableWindow(ui.zone_enabled[i],checked(r.enabled)&&stat);EnableWindow(ui.zone_color[i],active);EnableWindow(ui.zone_picker[i],active);}
}
void timer_display();
void page_display(){
 auto show_row=[](Row& r,bool show){for(auto h:{r.enabled,r.effect,r.brightness,r.speed,r.brightness_value,r.speed_value})visible(h,show);visible(r.direction,show&&selected(r.effect)==4);visible(r.color,show&&(&r!=&ui.keyboard)&&selected(r.effect)==0);visible(r.picker,show&&(&r!=&ui.keyboard)&&selected(r.effect)==0);};
 show_row(ui.keyboard,ui.page==0);for(int i=0;i<2;++i)show_row(ui.aux[i],ui.page==i+1);
 auto& r=current_row();bool stat=selected(r.effect)==0;bool zones=ui.page==0&&stat;
 visible(ui.direction_label,selected(r.effect)==4);visible(ui.zone_label,zones);visible(ui.aux_color_label,ui.page!=0&&stat);visible(ui.color_hint,false);visible(ui.rgb_divider,stat);
 auto move=[&](HWND c,int x,int y,int w,int ht){if(c)SetWindowPos(c,nullptr,px(x),px(y),px(w),px(ht),SWP_NOZORDER|SWP_NOACTIVATE);};
 const int width=stat?244:488;move(r.effect,16,157,width,250);move(r.speed,16,211,width-56,33);move(r.speed_value,16+width-48,211,48,24);move(r.brightness,16,266,width-56,28);move(r.brightness_value,16+width-48,266,48,24);move(r.direction,16,317,width,110);
 SetWindowTextW(ui.speed_label,ui.page==0?L"Velocidad (1–9)":L"Velocidad (1–5)");
 for(size_t i=0;i<4;++i){visible(ui.zone_enabled[i],zones);visible(ui.zone_color[i],zones);visible(ui.zone_picker[i],zones);}
 InvalidateRect(GetParent(ui.devices),nullptr,TRUE);
}
void populate_row(Row& r,const LedSettings& l,bool enabled){check(r.enabled,enabled);for(size_t j=0;j<effects.size();++j)if(l.effect==effects[j])select(r.effect,static_cast<int>(j));slider_set(r.brightness,l.effect==LedEffect::OperatingMode?50u:l.brightness);slider_set(r.speed,l.speed?l.speed:1);if(r.direction)select(r.direction,static_cast<int>(l.direction));if(r.color)set_color(r.color,l.color);if(l.effect!=LedEffect::Static&&l.effect!=LedEffect::OperatingMode)r.dynamic_color=l.color;}
void populate(const HardwarePreferences& p){UiUpdate update;auto z=rgb::expand(p);for(size_t i=0;i<z.size();++i)ui.committed_colors[i]=z[i].light.color;bool enabled=false;size_t first=0;for(size_t i=0;i<4;++i)if(z[i].enabled){if(!enabled)first=i;enabled=true;}for(size_t i=0;i<4;++i)if(z[i].enabled&&z[i].light.effect!=LedEffect::Static){first=i;break;}populate_row(ui.keyboard,z[first].light,enabled);bool dynamic=z[first].light.effect!=LedEffect::Static;bool legacy=false;try{(void)rgb::canonical_rgb(p);}catch(const std::invalid_argument&){legacy=true;}for(size_t i=0;i<4;++i){check(ui.zone_enabled[i],!enabled||dynamic||z[i].enabled);set_color(ui.zone_color[i],z[i].light.color);if(!dynamic&&z[i].enabled&&z[i].light.brightness!=z[first].light.brightness)legacy=true;}sync_keyboard();for(size_t i=0;i<2;++i){populate_row(ui.aux[i],z[i+4].light,z[i+4].enabled);sync_row(ui.aux[i]);}if(legacy)log_result(ui.file,"Legacy RGB preferences require review; no hardware writes",L"last_apply.log");}
LedSettings read_row(const Row& r,LedTarget target,unsigned mask,LedColor static_color){int e=selected(r.effect);if(e<0||e>=static_cast<int>(effects.size()))throw std::invalid_argument("Invalid effect");if(rgb::has_direction(effects[e])&&selected(r.direction)<0)throw std::invalid_argument("Invalid direction");return {target,mask,effects[e],e==3?0u:static_cast<unsigned>(slider_pos(r.brightness)),e==0||e==3?0u:static_cast<unsigned>(slider_pos(r.speed)),rgb::has_direction(effects[e])?static_cast<unsigned>(selected(r.direction)):0u,e==3?LedColor{0,0,0}:e!=0?r.dynamic_color:static_color};}
LedTarget target_for_page(int page){return page==0?LedTarget::Keyboard:page==1?LedTarget::Button:LedTarget::Lid;}
HardwarePreferences collect_ui(int page){auto z=rgb::empty_zones();if(page==0&&checked(ui.keyboard.enabled)){auto l=read_row(ui.keyboard,LedTarget::Keyboard,15,{0,0,0});for(size_t i=0;i<4;++i){if(l.effect==LedEffect::Static&&!checked(ui.zone_enabled[i]))continue;z[i].enabled=true;z[i].light=l;z[i].light.mask=1u<<i;if(l.effect==LedEffect::Static)z[i].light.color=ui.committed_colors[i];}}if(page>0){auto i=static_cast<size_t>(page-1);if(checked(ui.aux[i].enabled)){z[i+4].enabled=true;z[i+4].light=read_row(ui.aux[i],target_for_page(page),1,ui.committed_colors[i+4]);}}return rgb::collect(z,{});}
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
// HID and diagnostic logging; the UI never waits on the hardware mutex during edits.
void flush_rgb(HWND h,bool force=false){
 KillTimer(h,RGB_DEBOUNCE);if(ui.busy())return;
 const auto pending=ui.edits.take(GetTickCount64(),force);
 if(!pending){arm_rgb(h);return;}
 std::array<std::optional<HardwarePreferences>,3> desired;
 unsigned submitted=0;
 std::ostringstream rejected;
 for(int page=0;page<3;++page){const unsigned bit=1u<<page;if(!(pending&bit))continue;
  try{auto p=collect_ui(page);if(!(ui.failed_rgb&bit)&&rgb::same_target(ui.saved,p,target_for_page(page)))continue;desired[page]=std::move(p);submitted|=bit;}
  catch(const std::exception& e){ui.failed_rgb|=bit;rejected<<"RGB device "<<page<<" ERROR: "<<e.what()<<'\n';}
 }
 const auto pre_errors=rejected.str();
 if(!submitted){if(!pre_errors.empty())log_result(ui.file,pre_errors,L"last_apply.log");rgb_title(h);return;}
 auto file=ui.file;auto saved=ui.saved;
 ui.work=Ui::Work::RGB;timer_display();settings_panel::set_available(false);
 try{ui.worker=std::thread([file,saved=std::move(saved),desired=std::move(desired),submitted,pre_errors]() mutable {
  Ui::WorkResult result;result.saved=std::move(saved);
  try{std::ostringstream trace;trace<<pre_errors;
  for(int page=0;page<3;++page){const unsigned bit=1u<<page;if(!(submitted&bit))continue;
   try{auto next=rgb::replace_target(result.saved,*desired[page],target_for_page(page));
    OperationLock lock;
    apply_lights(*desired[page]);result.saved=std::move(next);
    result.succeeded|=bit;trace<<"RGB device "<<page<<": applied; pending close (no color readback)\n";
   }catch(const std::exception& e){result.failed|=bit;trace<<"RGB device "<<page<<" ERROR: "<<e.what()<<'\n';}
   catch(...){result.failed|=bit;trace<<"RGB device "<<page<<": unknown failure\n";}
  }
  log_result(file,trace.str(),L"last_apply.log");}catch(...){result.failed|=submitted&~result.succeeded;}ui.result=std::move(result);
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
void make_row(HWND h,Row& r,const wchar_t* name,int id,bool keyboard){
 r.enabled=control(h,L"BUTTON",name,BS_AUTOCHECKBOX|WS_TABSTOP,16,115,244,24,id+10);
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
 else {r.color=control(h,L"EDIT",L"",ES_UPPERCASE|WS_TABSTOP|ES_CENTER,286,157,102,24,0,WS_EX_CLIENTEDGE);
  r.picker=control(h,L"BUTTON",L"Elegir",BS_OWNERDRAW|WS_TABSTOP,396,157,108,24,PICK_AUX+id-201);SendMessageW(r.color,EM_SETLIMITTEXT,6,0);}

}
void draw_color(const DRAWITEMSTRUCT& d,HWND edit){
 auto dc=d.hDC;int dc_state=SaveDC(dc);RECT rc=d.rcItem;FillRect(dc,&rc,dark_ui::brush());dark_ui::rounded(dc,rc,px(10),dark_ui::field,dark_ui::line);
 const int index=color_index(edit);LedColor c=index>=0?ui.committed_colors[index]:LedColor{255,255,255};
 RECT sw=rc;InflateRect(&sw,-px(5),-px(5));sw.right=sw.left+px(19);
 SetDCBrushColor(dc,RGB(c.r,c.g,c.b));FillRect(dc,&sw,reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));FrameRect(dc,&sw,dark_ui::field_brush());
 rc.left=sw.right+px(4);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,((d.itemState&ODS_DISABLED)?dark_ui::disabled:dark_ui::fg));auto old=SelectObject(dc,ui.font);DrawTextW(dc,L"Elegir",-1,&rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);SelectObject(dc,old);if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&d.rcItem);if(dc_state)RestoreDC(dc,dc_state);
}
void timer_display(){
 if(!ui.hardware_page){visible(ui.timer,false);visible(ui.timer_status,false);return;}
 const bool reading=ui.work==Ui::Work::TimerRead, writing=ui.work==Ui::Work::TimerWrite;
 const auto value=rgb::timer_switch_value(ui.timer_state,reading||writing);
 if(!value){visible(ui.timer,false);EnableWindow(ui.timer,FALSE);}
 SetWindowTextW(ui.timer_status,reading?L"Consultando hardware...":writing?L"Verificando ajuste...":L"Sin verificar");
 visible(ui.timer_status,!value);
 if(value){
  SetWindowTextW(ui.timer,*value?L"Activado (30 s)":L"Desactivado");
  EnableWindow(ui.timer,!ui.busy()&&!ui.close_pending);visible(ui.timer,true);InvalidateRect(ui.timer,nullptr,TRUE);
 }
}
void sync_settings(){settings_panel::set_available(!ui.busy()&&!ui.close_pending);}
void start_timer(HWND h,std::optional<unsigned> requested){
 if(ui.busy()||ui.close_pending)return;
 auto file=ui.file;auto saved=ui.saved;
 KillTimer(h,RGB_DEBOUNCE);ui.work=requested?Ui::Work::TimerWrite:Ui::Work::TimerRead;timer_display();sync_settings();
 try{ui.worker=std::thread([file,saved=std::move(saved),requested]() mutable {
  Ui::WorkResult result;result.saved=std::move(saved);try{std::ostringstream trace;
  try{trace<<"Requested: "<<(requested?std::to_string(*requested):"read")<<" s\n";ComSession com;OperationLock lock;
   if(requested){set_keyboard_timeout(*requested,&trace);result.timer_observed=*requested;}
   else result.timer_observed=read_keyboard(&trace).timeout;
   trace<<(requested?"Timer: verified":"Timer: initial read verified");
  }catch(const std::exception& e){trace<<"TIMER ERROR: "<<e.what();}
  catch(...){trace<<"TIMER ERROR: unknown failure";}
  log_result(file,trace.str(),requested?L"last_timer.log":L"last_timer_read.log");}catch(...){}ui.result=std::move(result);
 });}catch(...){ui.work=Ui::Work::Idle;timer_display();sync_settings();arm_rgb(h);throw;}
}
// Only the normal close path writes preferences, after all workers and queued edits.
void finish_close(HWND h){
 flush_rgb(h,true);if(ui.busy())return;
 {OperationLock lock;rgb::save_rgb_on_close(ui.file,ui.initial,ui.saved);}
 DestroyWindow(h);
}
void finish_work(HWND h){
 if(!ui.worker.joinable())return;
 ui.worker.join();auto work=ui.work;auto result=std::move(ui.result);ui.work=Ui::Work::Idle;
 ui.saved=std::move(result.saved);
 if(work==Ui::Work::RGB){ui.failed_rgb=(ui.failed_rgb&~result.succeeded)|result.failed;rgb_title(h);}
 else ui.timer_state=result.timer_observed;
 timer_display();
 if(ui.close_pending){finish_close(h);}else {sync_settings();arm_rgb(h);}
}
void draw_timer(const DRAWITEMSTRUCT& d){
 auto dc=d.hDC;int dc_state=SaveDC(dc);auto rc=d.rcItem;FillRect(dc,&rc,dark_ui::brush());
 const auto value=rgb::timer_switch_value(ui.timer_state,ui.work==Ui::Work::TimerRead||ui.work==Ui::Work::TimerWrite);
 if(!value){if(dc_state)RestoreDC(dc,dc_state);return;}
 bool on=*value;bool disabled=(d.itemState&ODS_DISABLED)!=0;
 COLORREF bg=on&&!disabled&&ui.timer_state?dark_ui::blue:dark_ui::line;
 SetDCBrushColor(dc,bg);auto old=SelectObject(dc,GetStockObject(DC_BRUSH));auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
 int x=rc.left+px(4),y=rc.top+px(5),w=px(36),ht=px(20);
 RoundRect(dc,x,y,x+w,y+ht,ht,ht);SetDCBrushColor(dc,dark_ui::white);int k=on?x+w-px(16):x+px(4);Ellipse(dc,k,y+px(4),k+px(12),y+px(16));SelectObject(dc,old);SelectObject(dc,pen);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,(disabled?dark_ui::disabled:dark_ui::fg));auto f=SelectObject(dc,ui.font);wchar_t label[64]{};GetWindowTextW(d.hwndItem,label,64);rc.left+=px(46);DrawTextW(dc,label,-1,&rc,DT_LEFT|DT_VCENTER|DT_SINGLELINE);SelectObject(dc,f);if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&d.rcItem);if(dc_state)RestoreDC(dc,dc_state);
}
void make_ui(HWND h){
 ui.font=CreateFontW(-px(12),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 ui.heading=CreateFontW(-px(16),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 if(!ui.font||!ui.heading)throw std::runtime_error("Cannot create font");
 title_font(control(h,L"STATIC",L"PredatorSettings V0.5.15 PHN16-73",0,16,10,382,24));
 control(h,L"STATIC",L"By Abel Elias Ledo Amachi",0,16,36,382,18);
 ui.system_button=control(h,L"BUTTON",L"Sistema",BS_AUTOCHECKBOX|BS_PUSHLIKE|WS_TABSTOP,410,12,94,32,SYSTEM_PAGE);
 ui.system_title=control(h,L"STATIC",L"Configuración del sistema",0,16,76,380,24);visible(ui.system_title,false);
 control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,61,488,2);
 ui.devices=control(h,WC_TABCONTROLW,L"",WS_TABSTOP|WS_CLIPSIBLINGS|TCS_FIXEDWIDTH,16,69,488,34,DEVICES);
 for(auto n:{L"Teclado",L"Botón de perfiles",L"Logotipo exterior"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(n);if(TabCtrl_InsertItem(ui.devices,TabCtrl_GetItemCount(ui.devices),&item)==-1)throw std::runtime_error("Cannot create device tab");}
 TabCtrl_SetCurSel(ui.devices,0);TabCtrl_SetItemSize(ui.devices,px(159),px(30));
 ui.collect_rgb_controls=true;
 ui.rgb_divider=control(h,L"STATIC",L"",SS_ETCHEDVERT,272,115,2,226);
 ui.effect_label=control(h,L"STATIC",L"Efecto",0,16,138,244,18);
 ui.speed_label=control(h,L"STATIC",L"Velocidad",0,16,191,244,18);
 ui.brightness_label=control(h,L"STATIC",L"Brillo (%)",0,16,246,244,18);
 ui.direction_label=control(h,L"STATIC",L"Dirección",0,16,297,244,18);
 make_row(h,ui.keyboard,L"Teclado",200,true);
 make_row(h,ui.aux[0],L"Botón de perfiles",201,false);
 make_row(h,ui.aux[1],L"Logotipo exterior",202,false);
 ui.zone_label=control(h,L"STATIC",L"Colores estáticos por zona",0,286,115,218,22);
 ui.aux_color_label=control(h,L"STATIC",L"Color estático (RRGGBB)",0,286,115,218,22);
 ui.color_hint=control(h,L"STATIC",L"Color del efecto.\r\nEdición disponible en Estático.",0,286,120,218,55);
 const wchar_t* names[]={L"Zona 01",L"Zona 02",L"Zona 03",L"Zona 04"};
 for(size_t i=0;i<4;++i){int y=149+static_cast<int>(i)*43;
  ui.zone_enabled[i]=control(h,L"BUTTON",names[i],BS_AUTOCHECKBOX|WS_TABSTOP,286,y,68,25,230+static_cast<int>(i));
  ui.zone_color[i]=control(h,L"EDIT",L"",ES_UPPERCASE|WS_TABSTOP|ES_CENTER,357,y,65,25,0,WS_EX_CLIENTEDGE);
  ui.zone_picker[i]=control(h,L"BUTTON",L"Elegir",BS_OWNERDRAW|WS_TABSTOP,426,y,78,25,PICK_ZONE+static_cast<int>(i));
  SendMessageW(ui.zone_color[i],EM_SETLIMITTEXT,6,0);
 }
 // Timer belongs to System, not any RGB page.
 ui.collect_rgb_controls=false;
 auto panel=settings_panel::create(h,ui.font,ui.dpi);
 control(panel,L"STATIC",L"Apagar teclado tras 30 s de inactividad",0,16,164,244,24);
 ui.timer=control(panel,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,286,160,218,30,TIMER_SWITCH);
 visible(ui.timer,false);EnableWindow(ui.timer,FALSE);
 ui.timer_status=control(panel,L"STATIC",L"Consultando hardware...",SS_CENTERIMAGE,286,160,218,30);
 {OperationLock lock;ui.saved=rgb::load_rgb_preferences(ui.file);ui.initial=ui.saved;populate(ui.saved);}
 page_display();
 ui.ready=true;
 // Start verification before showing the parent window; its worker is asynchronous.
 try{start_timer(h,{});}catch(const std::exception& e){log_result(ui.file,e.what(),L"last_timer_read.log");timer_display();}
}
void show_page(HWND h,bool system,int page){
 if(system){commit_number(h,GetFocus());commit_color(h,GetFocus(),true);}
 {UiUpdate update;
  if(system){ui.hardware_page=true;for(auto child:ui.rgb_controls)visible(child,false);visible(ui.devices,false);visible(ui.system_title,true);}
  else{settings_panel::show(false);if(ui.hardware_page){ui.hardware_page=false;for(auto child:ui.rgb_controls)visible(child,true);}ui.page=page;TabCtrl_SetCurSel(ui.devices,page);visible(ui.devices,true);visible(ui.system_title,false);page_display();}
  check(ui.system_button,system);
 }
 if(system){settings_panel::show(true);sync_settings();}
 timer_display();
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){try{switch(msg){
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);
 case WM_CREATE:make_ui(h);return 0;
 case settings_panel::work_started_message:KillTimer(h,RGB_DEBOUNCE);timer_display();return 0;
 case WM_TIMER:if(w==RGB_DEBOUNCE){flush_rgb(h);return 0;}break;
 case WM_NOTIFY:{if(!ui.ready||ui.updating||ui.close_pending)break;auto header=reinterpret_cast<NMHDR*>(l);if(header&&header->hwndFrom==ui.devices&&header->code==TCN_SELCHANGE){int page=TabCtrl_GetCurSel(ui.devices);if(page>=0&&page<3)show_page(h,false,page);return 0;}break;}
 case WM_HSCROLL:{auto slider=reinterpret_cast<HWND>(l);int page=slider_page(slider);if(ui.ready&&!ui.updating&&!ui.close_pending&&page>=0&&IsWindowEnabled(slider)){auto& r=page==0?ui.keyboard:ui.aux[page-1];bool speed=slider==r.speed;auto& last=speed?r.last_speed:r.last_brightness;int next=slider_pos(slider);if(next!=last){last=next;set_num(speed?r.speed_value:r.brightness_value,static_cast<unsigned>(next));queue_rgb(h,page);}}return 0;}
 case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);if(d.CtlType==ODT_COMBOBOX){dark_ui::draw_combo_item(d);return TRUE;}int id=static_cast<int>(d.CtlID);if(id==TIMER_SWITCH){draw_timer(d);return TRUE;}if(id>=PICK_ZONE&&id<PICK_ZONE+4){draw_color(d,ui.zone_color[id-PICK_ZONE]);return TRUE;}if(id>=PICK_AUX&&id<PICK_AUX+2){draw_color(d,ui.aux[id-PICK_AUX].color);return TRUE;}break;}
 case WM_CLOSE:if(ui.close_pending)return 0;commit_number(h,GetFocus());commit_color(h,GetFocus(),true);ui.close_pending=true;settings_panel::begin_close();KillTimer(h,RGB_DEBOUNCE);EnableWindow(h,FALSE);finish_close(h);return 0;
 case WM_COMMAND:{int id=LOWORD(w);auto code=HIWORD(w);auto source=reinterpret_cast<HWND>(l);
  if(!ui.ready||ui.updating||ui.close_pending)return 0;
  if(code==EN_KILLFOCUS){if(numeric_page(source)>=0)commit_number(h,source);else commit_color(h,source,true);return 0;}
  if(code==EN_CHANGE){commit_color(h,source,false);return 0;}
  if(id==200&&code==CBN_SELCHANGE){sync_keyboard();page_display();queue_rgb(h,0);return 0;}
  if(id==210&&code==BN_CLICKED){sync_keyboard();queue_rgb(h,0);return 0;}
  if(id>=230&&id<=233&&code==BN_CLICKED){sync_keyboard();queue_rgb(h,0);return 0;}
  if(id>=201&&id<=202&&code==CBN_SELCHANGE){sync_row(ui.aux[id-201]);page_display();queue_rgb(h,id-200);return 0;}
  if(id>=211&&id<=212&&code==BN_CLICKED){sync_row(ui.aux[id-211]);queue_rgb(h,id-210);return 0;}
  if(code==CBN_SELCHANGE&&source==ui.keyboard.direction){queue_rgb(h,0);return 0;}
  if(code==BN_CLICKED){if(id>=PICK_ZONE&&id<PICK_ZONE+4){choose_color(h,ui.zone_color[id-PICK_ZONE]);return 0;}if(id>=PICK_AUX&&id<PICK_AUX+2){choose_color(h,ui.aux[id-PICK_AUX].color);return 0;}}
  if(id==SYSTEM_PAGE&&code==BN_CLICKED&&source==ui.system_button){show_page(h,!ui.hardware_page,ui.page);return 0;}
  if(id==TIMER_SWITCH&&code==BN_CLICKED&&source==ui.timer&&ui.hardware_page&&!ui.busy()){if(auto requested=rgb::timer_switch_request(ui.timer_state,false))start_timer(h,requested);return 0;}break;}
 case WM_DESTROY:ui.ready=false;ui.close_pending=true;KillTimer(h,RGB_DEBOUNCE);if(ui.worker.joinable())ui.worker.join();settings_panel::join();PostQuitMessage(0);return 0;
 }}catch(const std::exception& e){log_result(ui.file,std::string("ERROR: ")+e.what(),L"last_apply.log");if(msg==WM_CREATE)return -1;if(ui.close_pending){ui.close_pending=false;settings_panel::cancel_close();EnableWindow(h,TRUE);timer_display();sync_settings();}SetWindowTextW(h,L"PredatorSettings — operación sin guardar");return 0;}return DefWindowProcW(h,msg,w,l);}
int gui(HINSTANCE inst){Handle gate{CreateMutexW(nullptr,FALSE,L"Local\\PredatorSettings_GUI_PHN16_73")};if(!gate.h)throw std::runtime_error("Cannot create instance gate");if(GetLastError()==ERROR_ALREADY_EXISTS)return 0;ui.dpi=static_cast<int>(GetDpiForSystem());WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=dark_ui::brush();wc.lpszClassName=L"PredatorSettings.Native";if(!RegisterClassW(&wc))throw std::runtime_error("RegisterClass failed");RECT rect{0,0,px(520),px(406)};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;AdjustWindowRectEx(&rect,style,FALSE,0);HWND h=CreateWindowExW(0,wc.lpszClassName,L"PredatorSettings",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,inst,nullptr);if(!h){if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);return 2;}
 const BOOL dark=TRUE; (void)DwmSetWindowAttribute(h,20,&dark,sizeof(dark));
 const COLORREF caption=dark_ui::field,caption_text=dark_ui::fg; (void)DwmSetWindowAttribute(h,35,&caption,sizeof(caption)); (void)DwmSetWindowAttribute(h,36,&caption_text,sizeof(caption_text));
 const DWM_WINDOW_CORNER_PREFERENCE corner=DWMWCP_ROUND;
 (void)DwmSetWindowAttribute(h,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
 ShowWindow(h,SW_SHOW);MSG m{};int exit_code=0;
 // Wait for either a native thread to finish or a window message. No polling
 // and no posted completion; results are read only after join.
 for(;;){const bool rgb_worker=ui.worker.joinable();HANDLE handle=rgb_worker?ui.worker.native_handle():settings_panel::worker_handle();DWORD count=handle?1u:0u;
  auto wait=MsgWaitForMultipleObjectsEx(count,handle?&handle:nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  if(count&&wait==WAIT_OBJECT_0){try{if(rgb_worker)finish_work(h);else{settings_panel::finish();timer_display();if(ui.close_pending){finish_close(h);}else{sync_settings();arm_rgb(h);}}}catch(const std::exception& e){log_result(ui.file,e.what(),L"last_apply.log");ui.close_pending=false;settings_panel::cancel_close();EnableWindow(h,TRUE);timer_display();sync_settings();SetWindowTextW(h,L"PredatorSettings — operación sin guardar");}continue;}
  if(wait!=WAIT_OBJECT_0+count){exit_code=2;break;}
  if(!PeekMessageW(&m,nullptr,0,0,PM_REMOVE))continue;
  if(m.message==WM_QUIT){exit_code=static_cast<int>(m.wParam);break;}
  if(m.message==WM_KEYDOWN&&m.wParam==VK_RETURN&&(numeric_page(m.hwnd)>=0||color_index(m.hwnd)>=0)){
   try{if(numeric_page(m.hwnd)>=0)commit_number(h,m.hwnd);else commit_color(h,m.hwnd,true);}catch(const std::exception& e){log_result(ui.file,e.what(),L"last_apply.log");SetWindowTextW(h,L"PredatorSettings — operación sin guardar");}continue;
  }
  if(!IsDialogMessageW(h,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
 }
 if(ui.worker.joinable())ui.worker.join();settings_panel::join();if(IsWindow(h))DestroyWindow(h);if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);return exit_code;}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int){bool silent=false;try{int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(!args)return 2;silent=argc==2&&std::wstring(args[1])==L"--restore";bool valid=argc==1||silent;LocalFree(args);if(!valid)return 2;ui.file=config_path();if(silent)return restore(ui.file);SetProcessDPIAware();INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_STANDARD_CLASSES|ICC_BAR_CLASSES|ICC_TAB_CLASSES};InitCommonControlsEx(&icc);return gui(inst);}catch(const std::exception& e){if(!ui.file.empty())log_result(ui.file,std::string("ERROR: ")+e.what(),silent?L"last_restore.log":L"last_apply.log");return 2;}}
