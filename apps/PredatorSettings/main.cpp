#include "predator_version.hpp"
#include <windows.h>
#include <shellapi.h>
#include "../common/color_picker.hpp"
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <algorithm>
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
#include "preferences_dialog.hpp"
#include "preferences_store.hpp"
#include "settings_panel.hpp"
#include "settings_model.hpp"
#include "dark_ui.hpp"
#include "cooling_panel.hpp"
#include "hotkeys_host.hpp"
#include "hotkeys_panel.hpp"
#include "predator/activation.hpp"
#include "predator/config.hpp"
#include "predator/lighting.hpp"
#include "predator/keyboard.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
using namespace predator;
namespace {
constexpr int TIMER_SWITCH=settings_panel::timer_switch_id, DEVICES=102;
constexpr UINT_PTR RGB_DEBOUNCE=1, BATTERY_DEBOUNCE=2, COOLING_TICK=3, BRIGHTNESS_TICK=23;
constexpr int MODULE=800, CREDITS=799;
constexpr wchar_t credits_class[]=L"PredatorSettings.Credits";
constexpr std::array<const wchar_t*,5> credits_lines{L"By Abel Elias Ledo Amachi",L"a.ledo.amachi@gmail.com",L"PredatorSense Native v" PREDATOR_VERSION_W L" · PHN16-73",L"C++17 / Win32 · AMD64",L"Proyecto independiente de Acer"};
// Power source and remaining-charge notifications, using documented Windows GUIDs.
constexpr GUID acdc_source={0x5d3e9a59,0xe9D5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}};
constexpr GUID battery_percent={0xa7ad8041,0xb45a,0x4cae,{0x87,0xa3,0xee,0xcb,0xb4,0x68,0xa9,0xe1}};
constexpr int PICK_ZONE=310, PICK_AUX=320, RGB_POWER=330;
constexpr auto& effects=rgb::effects;
constexpr const wchar_t* effect_names[]={L"Directo",L"Estático",L"Respiración",L"Neón",L"Onda",L"Desplazamiento",L"Zoom",L"Meteoro",L"Destellos"};
struct Row { HWND effect{},brightness{},speed{},direction{},color{},picker{},brightness_value{},speed_value{}; int last_brightness=0,last_speed=1; LedEffect mode=LedEffect::Direct; };
struct Ui {
 Row keyboard{}; std::array<Row,2> aux{};
 std::array<HWND,4> zone_names{},zone_color{},zone_picker{};
 std::array<LedColor,6> committed_colors{};
 HWND rgb_power{},credits_popup{};
 std::optional<unsigned> ec_brightness; bool brightness_pending=false;
 std::optional<preferences_model::WindowPosition> position,initial_position;
 HWND rgb_divider{},effect_label{},timer{},direction_label{},devices{},aux_color_label{},brightness_label{},speed_label{};
 std::vector<HWND> rgb_controls; std::array<HWND,4> modules{}; hotkeys_panel::Panel hotkeys; bool hardware_page=false,cooling_page=false,hotkeys_page=false,collect_rgb_controls=false;
 cooling_panel::Panel cooling; std::optional<cooling::Request> cooling_pending; bool cooling_initial=true; std::atomic<bool> cooling_sample{false}; SensorChannel next_channel=SensorChannel::CpuTemperature; Sensors cooling_readings{}; ULONGLONG cooling_due=0;
 int system_scroll=0, system_content=0, system_viewport=0; bool fitting=false;
 int page=0; bool ready=false,updating=false,close_pending=false;
 rgb::EditQueue edits; unsigned failed_rgb=0, applied_rgb=0, effect_edits=0;
 enum class Work {Idle,RGB,RGBBatch,TimerRead,TimerWrite,BrightnessRead,CoolingRead,CoolingWrite,SaveRgb}; Work work=Work::Idle;
 std::thread worker;
 struct WorkResult {rgb::Preferences saved; unsigned succeeded=0,failed=0; std::optional<unsigned> timer_observed,ec_observed; std::optional<FansState> fans; std::optional<SensorChannel> channel; std::optional<uint16_t> sensor; bool fans_read=false,save_ok=false,batch_ok=false,all_saved=false;std::string cooling_error;} result;
 std::optional<unsigned> timer_state; bool timer_requested=false;
 HPOWERNOTIFY source_notify{},percent_notify{};
 rgb::Preferences saved, initial, draft; HFONT font{},heading{},credits_small{}; int dpi=96; std::filesystem::path file;
 bool busy() const noexcept {return work!=Work::Idle||settings_panel::busy();}
} ui;
struct UiUpdate {bool old=ui.updating;UiUpdate(){ui.updating=true;}~UiUpdate(){ui.updating=old;}};
struct Handle { HANDLE h=nullptr; ~Handle(){if(h)CloseHandle(h);} };

// Same global hardware mutex as the existing libraries; nested acquisition is recursive on Windows.
void apply_lights(const rgb::Preferences& p){
 auto adjusted=p;std::optional<unsigned> keyboard;
 if(p.devices[0].active){auto e=*p.devices[0].active;auto m=rgb::remembered(p,LedTarget::Keyboard,e);keyboard=p.muted?0u:rgb::keyboard_brightness(m.brightness);if(!p.muted){m.brightness=*keyboard?*keyboard:100u;rgb::remember(adjusted,LedTarget::Keyboard,m,true);}}
 auto batch=rgb::active_reports(adjusted);if(p.muted)batch.erase(std::remove_if(batch.begin(),batch.end(),[](const auto& l){return l.target==LedTarget::Keyboard;}),batch.end());if(batch.empty()&&!keyboard)return;ComSession com;if(!batch.empty())set_lights(batch);if(keyboard)set_keyboard_brightness(*keyboard,nullptr,true);
}
int restore(){try{OperationLock lock;apply_lights(preferences_store::load().lighting);return 0;}catch(...){return 2;}}
// Transient resume process; never touches the keyboard or Fn brightness.
int restore_aux(){try{
 Handle gate{CreateMutexW(nullptr,FALSE,L"Local\\PredatorNative.ResumeAux.PHN16-73")};const auto existed=GetLastError();if(!gate.h)return 2;if(existed==ERROR_ALREADY_EXISTS)return 0;
 ComSession com;unsigned pending=6;
 for(unsigned attempt=0;attempt<2&&pending;++attempt){
  try{OperationLock lock;auto batch=rgb::resume_aux_reports(preferences_store::load().lighting);unsigned failed=0;
   for(const auto& l:batch){const unsigned bit=1u<<rgb::target_index(l.target);if(!(pending&bit))continue;try{set_lights({l});}catch(...){failed|=bit;}}
   pending=failed;
  }catch(...){}
  if(pending&&attempt==0)Sleep(2000);
 }
 return pending?2:0;
}catch(...){return 2;}}
int px(int n){return MulDiv(n,ui.dpi,96);}
constexpr int credits_padding=10,credits_row=18,credits_rule_gap=6,credits_radius=8;
constexpr COLORREF credits_bg=RGB(250,250,250);
int credits_row_top(size_t i){return px(credits_padding)+static_cast<int>(i)*px(credits_row)+(i>=2?px(credits_rule_gap):0);}
HFONT credits_font(size_t){return ui.credits_small;}
void close_credits(){
 if(!ui.credits_popup)return;
 auto panel=ui.credits_popup;ui.credits_popup=nullptr;
 auto owner=GetWindow(panel,GW_OWNER);RECT area{};GetWindowRect(panel,&area);
 if(owner)MapWindowPoints(HWND_DESKTOP,owner,reinterpret_cast<POINT*>(&area),2);
 DestroyWindow(panel);
 if(owner)RedrawWindow(owner,&area,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
LRESULT CALLBACK credits_proc(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
 if(msg==WM_NCHITTEST)return HTCLIENT;
 if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_PAINT){
  PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);RECT client{};GetClientRect(h,&client);
  dark_ui::fill(dc,client,credits_bg);
  if(auto shape=CreateRoundRectRgn(0,0,client.right,client.bottom,px(2*credits_radius),px(2*credits_radius))){
   auto brush=static_cast<HBRUSH>(GetStockObject(DC_BRUSH));SetDCBrushColor(dc,dark_ui::line);
   FrameRgn(dc,shape,brush,1,1);DeleteObject(shape);
  }
  const int y=credits_row_top(2)-px(credits_rule_gap)/2;
  dark_ui::fill(dc,{px(credits_padding),y,client.right-px(credits_padding),y+1},dark_ui::line);
  const int saved=SaveDC(dc);SetMapMode(dc,MM_TEXT);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,dark_ui::fg);
  for(size_t i=0;i<credits_lines.size();++i){
   SelectObject(dc,credits_font(i));const int top=credits_row_top(i);
   RECT r{px(credits_padding),top,client.right-px(credits_padding),top+px(credits_row)};
   DrawTextW(dc,credits_lines[i],-1,&r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
  }
  if(saved)RestoreDC(dc,saved);EndPaint(h,&ps);return 0;
 }
 if(msg==WM_NCDESTROY&&ui.credits_popup==h)ui.credits_popup=nullptr;
 return DefWindowProcW(h,msg,w,l);
}
void toggle_credits(HWND owner,HWND button){
 if(ui.credits_popup){close_credits();return;}
 HDC dc=GetDC(owner);if(!dc)return;int text_width=0;const int saved=SaveDC(dc);
 for(size_t i=0;i<credits_lines.size();++i){SelectObject(dc,credits_font(i));SIZE size{};if(GetTextExtentPoint32W(dc,credits_lines[i],lstrlenW(credits_lines[i]),&size))text_width=(std::max)(text_width,static_cast<int>(size.cx));}
 RestoreDC(dc,saved);ReleaseDC(owner,dc);
 RECT anchor{},client{};if(!GetWindowRect(button,&anchor)||!GetClientRect(owner,&client))return;
 MapWindowPoints(HWND_DESKTOP,owner,reinterpret_cast<POINT*>(&anchor),2);
 const int margin=px(8);
 const int available=static_cast<int>(client.right)-2*margin;
 const int width=(std::min)(available,text_width+2*px(credits_padding)+px(2));
 const int height=credits_row_top(credits_lines.size())+px(credits_padding);
 const int x=(std::max)(margin,(std::min)(static_cast<int>(anchor.right)-width,static_cast<int>(client.right)-margin-width));
 const int y=static_cast<int>(anchor.bottom)+px(4);
 if(width<=2*px(credits_padding)||y+height>client.bottom)return;
 auto inst=GetModuleHandleW(nullptr);WNDCLASSW wc{};wc.lpfnWndProc=credits_proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=credits_class;
 if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
 POINT origin{x,y};if(!ClientToScreen(owner,&origin))return;
 auto panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,credits_class,L"Créditos",WS_POPUP,origin.x,origin.y,width,height,owner,nullptr,inst,nullptr);
 if(!panel)return;
 auto shape=CreateRoundRectRgn(0,0,width,height,px(2*credits_radius),px(2*credits_radius));
 if(!shape){DestroyWindow(panel);return;}
 if(!SetWindowRgn(panel,shape,TRUE)){DeleteObject(shape);DestroyWindow(panel);return;}
 // One independent paint surface; never clips against owner controls.
 const DWMNCRENDERINGPOLICY policy=DWMNCRP_DISABLED;
 (void)DwmSetWindowAttribute(panel,DWMWA_NCRENDERING_POLICY,&policy,sizeof(policy));
 ui.credits_popup=panel;
 if(!SetWindowPos(panel,HWND_TOP,origin.x,origin.y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW)){close_credits();return;}
 RedrawWindow(panel,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0,DWORD ex=0){auto hnd=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(h),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!hnd)throw std::runtime_error("Cannot create control");SendMessageW(hnd,WM_SETFONT,reinterpret_cast<WPARAM>(ui.font),TRUE);dark_ui::attach(hnd,cls,style);if(ui.collect_rgb_controls)ui.rgb_controls.push_back(hnd);return hnd;}
void add(HWND c,const wchar_t* s){SendMessageW(c,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));}
void select(HWND c,int n){SendMessageW(c,CB_SETCURSEL,n,0);}
int selected(HWND c){return static_cast<int>(SendMessageW(c,CB_GETCURSEL,0,0));}
void set_num(HWND h,unsigned n){SetWindowTextW(h,std::to_wstring(n).c_str());}
std::wstring text(HWND h){int n=GetWindowTextLengthW(h);if(n<0||n>64)throw std::invalid_argument("Input too long");std::wstring s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
void set_color(HWND h,LedColor c){wchar_t b[7]{};swprintf_s(b,L"%02X%02X%02X",unsigned(c.r),unsigned(c.g),unsigned(c.b));SetWindowTextW(h,b);}
void visible(HWND h,bool yes){if(h)ShowWindow(h,yes?SW_SHOW:SW_HIDE);}
int slider_pos(HWND h){auto n=static_cast<int>(SendMessageW(h,TBM_GETPOS,0,0));return h==ui.keyboard.brightness?n*25:n;}
void slider_set(HWND h,unsigned n){SendMessageW(h,TBM_SETPOS,TRUE,h==ui.keyboard.brightness?rgb::keyboard_brightness(n)/25:n);}
void slider_range(HWND h,unsigned lo,unsigned hi){SendMessageW(h,TBM_SETRANGEMIN,FALSE,lo);SendMessageW(h,TBM_SETRANGEMAX,TRUE,hi);SendMessageW(h,TBM_SETTICFREQ,1,0);SendMessageW(h,TBM_SETPAGESIZE,0,1);}
Row& current_row(){return ui.page==0?ui.keyboard:ui.aux[ui.page-1];}
LedTarget target_for_page(int page){return rgb::target_at(static_cast<size_t>(page));}
Row& row_for_page(int page){return page==0?ui.keyboard:ui.aux[page-1];}
LedTarget row_target(const Row& r){return &r==&ui.keyboard?LedTarget::Keyboard:&r==&ui.aux[0]?LedTarget::Button:LedTarget::Lid;}
void row_values(Row& r){UiUpdate update;r.last_brightness=slider_pos(r.brightness);r.last_speed=slider_pos(r.speed);set_num(r.brightness_value,static_cast<unsigned>(r.last_brightness));if(rgb::has_speed(r.mode))set_num(r.speed_value,static_cast<unsigned>(r.last_speed));else SetWindowTextW(r.speed_value,L"—");}
void sync_row(Row& r){UiUpdate update;const bool dyn=rgb::has_speed(r.mode),colored=rgb::color_count(row_target(r),r.mode)!=0;EnableWindow(r.speed,dyn);EnableWindow(r.speed_value,dyn);if(r.direction)EnableWindow(r.direction,rgb::has_direction(r.mode));if(r.color)EnableWindow(r.color,colored);if(r.picker)EnableWindow(r.picker,colored);row_values(r);}
void sync_keyboard(){UiUpdate update;auto& r=ui.keyboard;sync_row(r);const auto n=rgb::color_count(LedTarget::Keyboard,r.mode);for(size_t i=0;i<4;++i){EnableWindow(ui.zone_color[i],i<n);EnableWindow(ui.zone_picker[i],i<n);}}
void sync_rgb_actions(){
 UiUpdate update;const bool batch=ui.work==Ui::Work::RGBBatch;
 const bool editable=!ui.saved.muted&&!batch;
 for(int i=0;i<3;++i){auto& r=row_for_page(i);EnableWindow(r.effect,editable);EnableWindow(r.brightness,editable);EnableWindow(r.brightness_value,editable);sync_row(r);
  if(!editable)for(auto c:{r.speed,r.speed_value,r.direction,r.color,r.picker})if(c)EnableWindow(c,FALSE);
 }
 sync_keyboard();if(!editable)for(size_t i=0;i<4;++i){EnableWindow(ui.zone_color[i],FALSE);EnableWindow(ui.zone_picker[i],FALSE);}
 if(ui.rgb_power){EnableWindow(ui.rgb_power,!batch);InvalidateRect(ui.rgb_power,nullptr,FALSE);}
}
void timer_display();
// System is a child panel: keep the common header fixed and scroll only it.
void scroll_system(HWND h,int pos){
 if(!ui.hardware_page)return;
 ui.system_scroll=settings::layout::clamp_scroll(pos,ui.system_content,ui.system_viewport);
 if(auto panel=settings_panel::window())SetWindowPos(panel,nullptr,0,px(settings::layout::panel_top)-ui.system_scroll,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
 SCROLLINFO info{sizeof(info),SIF_POS};info.nPos=ui.system_scroll;SetScrollInfo(h,SB_VERT,&info,TRUE);
 // Prevent the panel from painting over the fixed module navigation (child clipping).
 if(auto panel=settings_panel::window()){
  HRGN previous=CreateRectRgn(0,0,0,0);
  const bool clipped=previous&&GetWindowRgn(panel,previous)!=ERROR;
  if(!ui.system_scroll){if(clipped)SetWindowRgn(panel,nullptr,TRUE);}
  else {RECT r{};GetClientRect(panel,&r);auto region=CreateRectRgn(0,ui.system_scroll,r.right,r.bottom);
   if(region){if(clipped&&EqualRgn(previous,region))DeleteObject(region);else if(!SetWindowRgn(panel,region,TRUE))DeleteObject(region);}}
  if(previous)DeleteObject(previous);
 }
 RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
void remember_position(HWND h){if(!ui.ready||IsIconic(h))return;RECT r{};if(GetWindowRect(h,&r))ui.position=preferences_model::WindowPosition{static_cast<int>(r.left),static_cast<int>(r.top)};}
void restore_position(HWND h){
 if(!ui.initial_position){remember_position(h);return;}
 RECT r{};if(!GetWindowRect(h,&r))return;auto p=*ui.initial_position;
 POINT point{p.x,p.y};MONITORINFO info{sizeof(info)};
 if(GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST),&info)){
  auto w=info.rcWork;p=preferences_model::clamp_position(p,w.left,w.top,w.right,w.bottom,r.right-r.left,r.bottom-r.top);
 }
 SetWindowPos(h,nullptr,p.x,p.y,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE);remember_position(h);
}
void fit_window(HWND h){
 if(ui.fitting||IsIconic(h))return;
 struct Guard{bool& b;Guard(bool& v):b(v){b=true;}~Guard(){b=false;}} guard(ui.fitting);
 const auto effect=current_row().mode;
 const auto rgb_layout=settings::layout::rgb_layout(rgb::has_speed(effect),rgb::has_direction(effect),rgb::color_count(target_for_page(ui.page),effect)!=0);
 const int desired=px(ui.hotkeys_page?settings::layout::panel_top+ui.hotkeys.height()+7:ui.cooling_page?settings::layout::panel_top+ui.cooling.height():ui.hardware_page?settings::layout::system_height(settings_panel::battery_expanded(),settings_panel::cpu_extra_height()):rgb_layout.height);
 RECT client{},window{};if(!GetClientRect(h,&client)||!GetWindowRect(h,&window))return;
 const int nonclient=window.bottom-window.top-(client.bottom-client.top);
 int height=desired,top=window.top;MONITORINFO monitor{sizeof(MONITORINFO)};
 if(GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor)){
  // RECT uses LONG on Win32; the layout model uses int coordinates.
  const int work_top=static_cast<int>(monitor.rcWork.top);
  const int work_bottom=static_cast<int>(monitor.rcWork.bottom);
  if(ui.hardware_page)height=settings::layout::viewport_height(desired,(std::max)(px(settings::layout::panel_top+80),work_bottom-work_top-nonclient));
  top=(std::max)(work_top,(std::min)(top,work_bottom-height-nonclient));
 }
 const bool scroll=ui.hardware_page&&desired>height;
 ui.system_content=ui.hardware_page?desired-px(settings::layout::panel_top):0;
 ui.system_viewport=ui.hardware_page?height-px(settings::layout::panel_top):0;
 ShowScrollBar(h,SB_VERT,scroll);
 if(!scroll)ui.system_scroll=0;
 SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};info.nMin=0;info.nMax=(std::max)(0,ui.system_content-1);info.nPage=static_cast<UINT>((std::max)(0,ui.system_viewport));info.nPos=settings::layout::clamp_scroll(ui.system_scroll,ui.system_content,ui.system_viewport);if(scroll)SetScrollInfo(h,SB_VERT,&info,TRUE);
 GetClientRect(h,&client);GetWindowRect(h,&window);
 const int width=px(settings::layout::width)+(window.right-window.left)-(client.right-client.left);
 if(client.bottom!=height||client.right!=px(settings::layout::width)||window.top!=top)SetWindowPos(h,nullptr,window.left,top,width,height+nonclient,SWP_NOZORDER|SWP_NOACTIVATE);
 if(ui.hardware_page)scroll_system(h,info.nPos);
}
void page_display(){
 auto show_row=[](Row& r,bool show){for(auto h:{r.effect,r.brightness,r.brightness_value})visible(h,show);visible(r.speed,show&&rgb::has_speed(r.mode));visible(r.speed_value,show&&rgb::has_speed(r.mode));visible(r.direction,show&&rgb::has_direction(r.mode));const bool colored=rgb::color_count(row_target(r),r.mode)!=0;visible(r.color,show&&colored);visible(r.picker,show&&colored);};
 show_row(ui.keyboard,ui.page==0);for(int i=0;i<2;++i)show_row(ui.aux[i],ui.page==i+1);
 auto& r=current_row();const auto n=rgb::color_count(target_for_page(ui.page),r.mode);const bool wave=rgb::has_direction(r.mode);
 visible(ui.direction_label,wave);visible(ui.speed_label,rgb::has_speed(r.mode));visible(ui.aux_color_label,ui.page!=0&&n);visible(ui.rgb_divider,n!=0);
 const auto l=settings::layout::rgb_layout(rgb::has_speed(r.mode),wave,n!=0);
 auto move=[&](HWND c,int x,int y,int w,int ht){if(c)SetWindowPos(c,nullptr,px(x),px(y),px(w),px(ht),SWP_NOZORDER|SWP_NOACTIVATE);};
 const int width=488;move(ui.effect_label,16,l.effect_label,244,18);move(r.effect,16,l.effect,width,250);
 move(ui.speed_label,16,l.speed_label,244,18);move(r.speed,16,l.speed,width-58,28);move(r.speed_value,16+width-48,l.speed,48,25);
 move(ui.brightness_label,16,l.brightness_label,488,18);move(r.brightness,16,l.brightness,width-58,28);move(r.brightness_value,16+width-48,l.brightness,48,25);
 move(ui.direction_label,16,l.direction_label,244,18);move(r.direction,16,l.direction,width,110);
 move(ui.rgb_divider,16,l.divider,488,2);move(ui.aux_color_label,16,l.color_label,244,20);
 move(r.picker,16,l.picker,118,32);move(r.color,16,l.color,118,25);
 SetWindowTextW(ui.speed_label,ui.page==0?L"Velocidad (1–9)":L"Velocidad (1–5)");
 SetWindowTextW(ui.zone_names[0],n==4?L"Zona 01":L"Color global");
 for(size_t i=0;i<4;++i){const int x=16+static_cast<int>(i)*123;move(ui.zone_names[i],x,l.color_label,118,20);move(ui.zone_picker[i],x,l.picker,118,32);move(ui.zone_color[i],x,l.color,118,25);const bool show=ui.page==0&&i<n;visible(ui.zone_names[i],show);visible(ui.zone_color[i],show);visible(ui.zone_picker[i],show);}
 sync_rgb_actions();fit_window(GetParent(ui.devices));InvalidateRect(GetParent(ui.devices),nullptr,TRUE);
}
void populate_mode(int page,const rgb::Mode& m){UiUpdate update;auto& r=row_for_page(page);r.mode=m.effect;select(r.effect,static_cast<int>(rgb::mode_index(m.effect)));slider_set(r.brightness,m.brightness);slider_set(r.speed,m.speed?m.speed:1);if(r.direction)select(r.direction,static_cast<int>(m.direction));if(page==0){for(size_t i=0;i<4;++i){ui.committed_colors[i]=m.colors[i];set_color(ui.zone_color[i],m.colors[i]);InvalidateRect(ui.zone_picker[i],nullptr,TRUE);}sync_keyboard();}else{ui.committed_colors[page+3]=m.colors[0];set_color(r.color,m.colors[0]);InvalidateRect(r.picker,nullptr,TRUE);sync_row(r);}}
void populate(const rgb::Preferences& p){ui.draft=p;for(int page=0;page<3;++page){auto t=target_for_page(page);populate_mode(page,rgb::remembered(p,t,p.devices[page].active.value_or(LedEffect::Direct)));}}
rgb::Mode collect_ui(int page){const auto& r=row_for_page(page);auto t=target_for_page(page);rgb::Mode m;m.effect=r.mode;m.brightness=static_cast<unsigned>(slider_pos(r.brightness));m.speed=rgb::has_speed(m.effect)?static_cast<unsigned>(slider_pos(r.speed)):0u;m.direction=rgb::has_direction(m.effect)?static_cast<unsigned>(selected(r.direction)):0u;for(unsigned i=0;i<rgb::color_count(t,m.effect);++i)m.colors[i]=ui.committed_colors[page==0?i:page+3];(void)rgb::reports(t,m);return m;}
void switch_mode(int page){auto& r=row_for_page(page);int next=selected(r.effect);if(next<0||next>=static_cast<int>(page==0?effects.size():4u))throw std::invalid_argument("Invalid effect selection");if(effects[next]==r.mode)return;auto t=target_for_page(page);rgb::remember(ui.draft,t,collect_ui(page),false);auto m=rgb::remembered(ui.draft,t,effects[next]);if(page==0)m.brightness=static_cast<unsigned>(slider_pos(r.brightness));populate_mode(page,m);}
void rgb_title(HWND h){SetWindowTextW(h,ui.failed_rgb?L"PredatorSense Native — RGB sin guardar":L"PredatorSense Native");}
void timer_display();
void sync_settings();
void arm_rgb(HWND h){
 KillTimer(h,RGB_DEBOUNCE);
 if(ui.busy()||ui.close_pending||!ui.edits.pending())return;
 auto delay=ui.edits.remaining(GetTickCount64());
 if(!SetTimer(h,RGB_DEBOUNCE,delay?delay:1,nullptr))throw std::runtime_error("RGB debounce timer failed");
}
void queue_rgb(HWND h,int page,bool brightness_only=false){if(!ui.ready||ui.updating||ui.close_pending||ui.saved.muted||ui.work==Ui::Work::RGBBatch||page<0)return;if(ui.edits.mark(static_cast<unsigned>(page),GetTickCount64())){if(!brightness_only)ui.effect_edits|=1u<<page;arm_rgb(h);}}
// UI thread snapshots all requested device settings. A one-shot worker owns COM,
// HID; the UI never waits on the hardware mutex during edits.
void flush_rgb(HWND h,bool force=false){
 KillTimer(h,RGB_DEBOUNCE);if(ui.busy())return;
 const auto pending=ui.edits.take(GetTickCount64(),force);
 if(!pending){arm_rgb(h);return;}
 const auto effect_edits=ui.effect_edits&pending;ui.effect_edits&=~pending;
 std::array<std::optional<rgb::Mode>,3> desired;
 unsigned submitted=0;
 for(int page=0;page<3;++page){const unsigned bit=1u<<page;if(!(pending&bit))continue;
  try{auto p=collect_ui(page);if(page!=0&&(ui.applied_rgb&bit)&&!(ui.failed_rgb&bit)&&rgb::same_target(ui.saved,target_for_page(page),p))continue;desired[page]=std::move(p);submitted|=bit;}
  catch(...){ui.failed_rgb|=bit;}
 }
 if(!submitted){rgb_title(h);sync_settings();return;}
 auto saved=ui.saved;
 ui.work=Ui::Work::RGB;timer_display();settings_panel::set_available(false);
 try{ui.worker=std::thread([saved=std::move(saved),desired=std::move(desired),submitted,effect_edits]() mutable {
  Ui::WorkResult result;result.saved=std::move(saved);
  try{
  for(int page=0;page<3;++page){const unsigned bit=1u<<page;if(!(submitted&bit))continue;
   try{auto next=result.saved;rgb::remember(next,target_for_page(page),*desired[page],true);
    OperationLock lock;
    ComSession com;
    const bool brightness_only=(effect_edits&bit)==0;
    const auto route=rgb::brightness_route(target_for_page(page),brightness_only);
    if(route.a0&&!route.a4){next=result.saved;auto active=next.devices[0].active;if(active){auto remembered=rgb::remembered(next,LedTarget::Keyboard,*active);remembered.brightness=desired[page]->brightness;rgb::remember(next,LedTarget::Keyboard,remembered,true);}}
    if(route.a4){auto effect=*desired[page];if(page==0&&effect.brightness==0)effect.brightness=100;set_lights(rgb::reports(target_for_page(page),effect));}
    if(route.a0)set_keyboard_brightness(desired[page]->brightness,nullptr,route.a4);
    result.saved=std::move(next);
    // Persist aux settings even if the GUI remains open during suspension.
    if(page!=0)preferences_store::save_lighting(result.saved);
    result.succeeded|=bit;
   }catch(...){result.failed|=bit;}
  }
  }catch(...){result.failed|=submitted&~result.succeeded;}ui.result=std::move(result);
 });}catch(...){ui.work=Ui::Work::Idle;ui.failed_rgb|=submitted;timer_display();settings_panel::set_available(!ui.close_pending);rgb_title(h);throw;}
}
bool rgb_action_ready(HWND h){
 if(ui.busy()||ui.edits.pending()){
  MessageBoxW(h,L"Hay una operación pendiente. Vuelve a intentarlo cuando finalice.",L"Iluminación",MB_OK|MB_ICONINFORMATION);return false;
 }return true;
}
void start_rgb_batch(HWND h,rgb::Preferences next,std::optional<hotkeys_model::Preferences> hotkeys={}){
 if(!rgb_action_ready(h))return;
 auto batch=rgb::active_reports(next);if(batch.empty()&&!hotkeys)throw std::invalid_argument("Empty RGB batch");
 auto previous=ui.saved;ui.work=Ui::Work::RGBBatch;if(hotkeys)for(auto c:ui.modules)EnableWindow(c,FALSE);sync_rgb_actions();timer_display();settings_panel::set_available(false);
 try{ui.worker=std::thread([previous=std::move(previous),next=std::move(next),batch=std::move(batch),hotkeys]() mutable {
  Ui::WorkResult r;r.saved=previous;
  try{OperationLock lock;try{if(!batch.empty())apply_lights(next);if(hotkeys){preferences_store::save_all({next,*hotkeys});r.all_saved=true;}else preferences_store::save_lighting(next);r.saved=std::move(next);r.batch_ok=true;}catch(...){try{auto old=rgb::active_reports(previous);if(!batch.empty()&&!old.empty())apply_lights(previous);}catch(...){}}}catch(...){}
  ui.result=std::move(r);
 });}catch(...){ui.work=Ui::Work::Idle;for(auto c:ui.modules)EnableWindow(c,TRUE);sync_rgb_actions();timer_display();settings_panel::set_available(true);throw;}
}
void toggle_rgb_power(HWND h){
 if(!rgb_action_ready(h))return;
 if(!rgb::complete(ui.saved)){MessageBoxW(h,L"Configura primero el teclado, el botón de perfiles y el logotipo. Así podremos restaurar exactamente los tres dispositivos.",L"Iluminación",MB_OK|MB_ICONINFORMATION);return;}
 if(ui.failed_rgb&&MessageBoxW(h,L"Hay ajustes RGB sin confirmar. ¿Aplicar el apagado o encendido utilizando las últimas preferencias guardadas?",L"Iluminación",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
 auto next=ui.saved;next.muted=!next.muted;start_rgb_batch(h,std::move(next));
}
void general_preferences(HWND h,int choice){
 if(!rgb_action_ready(h)||ui.hotkeys.worker_handle())return;
 try{
  if(choice==1){auto path=preference_dialog::choose(h,true,L"PredatorNative.ini");if(!path)return;
   if(preference_dialog::same_file(*path,ui.file))throw std::runtime_error("Internal file");
   auto settings=preferences_store::load();settings.lighting=ui.saved;preferences_store::write_backup(*path,settings);return;}
  preferences_model::Settings next;
  if(choice==2){auto path=preference_dialog::choose(h,false,L"");if(!path)return;next=preferences_store::read_backup(*path);}
  else if(choice==3){next.lighting=rgb::default_preferences();}
  else return;
  if(MessageBoxW(h,L"¿Sustituir las preferencias de iluminación y Hotkeys? Se aplicarán únicamente los dispositivos RGB presentes en la configuración. No se cambiarán el perfil activo, el inicio con Windows, los ventiladores, el firmware ni el plan energético.",L"Preferencias",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES)start_rgb_batch(h,std::move(next.lighting),next.hotkeys);
 }catch(...){MessageBoxW(h,L"No se pudieron procesar las preferencias. Comprueba que el archivo sea válido y accesible.",L"Preferencias",MB_OK|MB_ICONWARNING);}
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
 if(!next||(!speed&&page==0&&!rgb::native_keyboard_brightness(*next))){UiUpdate update;set_num(edit,old);return;}
 if(text(edit)!=std::to_wstring(*next)){UiUpdate update;set_num(edit,*next);}if(*next!=old){slider_set(slider,*next);if(speed)r.last_speed=static_cast<int>(*next);else r.last_brightness=static_cast<int>(*next);queue_rgb(h,page,!speed);}
}
// Local color preview; only an accepted value enters the existing RGB queue.
void choose_color(HWND parent,HWND edit){
 const int index=color_index(edit);if(index<0||!ui.ready||ui.updating||ui.close_pending||!IsWindowEnabled(edit))return;
 if(auto selected=color_picker::choose(parent,ui.committed_colors[index])){
  if(ui.close_pending||!IsWindow(edit))return;
  set_color(edit,*selected);
  if(ui.failed_rgb&(1u<<color_page(index)))queue_rgb(parent,color_page(index));
 }
}
void make_row(HWND h,Row& r,int id,bool keyboard){
 r.effect=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,16,157,244,250,id);
 for(size_t j=0;j<(keyboard?9u:4u);++j)add(r.effect,effect_names[j]);
 r.speed=control(h,TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,16,211,194,33,400+id);
 slider_range(r.speed,1,rgb::speed_max(keyboard?LedTarget::Keyboard:LedTarget::Button));
 r.speed_value=control(h,L"EDIT",L"",ES_NUMBER|ES_CENTER|ES_AUTOHSCROLL|WS_TABSTOP,214,211,46,24,0,WS_EX_CLIENTEDGE);
 SendMessageW(r.speed_value,EM_SETLIMITTEXT,3,0);
 r.brightness=control(h,TRACKBAR_CLASSW,L"",(keyboard?TBS_AUTOTICKS:TBS_NOTICKS)|WS_TABSTOP,16,266,194,28,500+id);
 slider_range(r.brightness,0,keyboard?4:100);SendMessageW(r.brightness,TBM_SETPAGESIZE,0,keyboard?1:10);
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
bool rgb_visible() noexcept {return !ui.hardware_page&&!ui.cooling_page&&!ui.hotkeys_page;}
void timer_display(){
 const auto value=rgb::timer_switch_value(ui.timer_state,false);
 SetWindowTextW(ui.timer,value?(*value?L"Activado":L"Desactivado"):L"");visible(ui.timer,ui.hardware_page&&value.has_value());EnableWindow(ui.timer,value.has_value()&&!ui.busy()&&!ui.close_pending);if(ui.timer)InvalidateRect(ui.timer,nullptr,TRUE);
}
void start_timer(HWND h,std::optional<unsigned> requested);
void start_brightness(HWND h){
 if(ui.busy()||ui.close_pending)return;
 auto saved=ui.saved;ui.brightness_pending=false;
 KillTimer(h,RGB_DEBOUNCE);ui.work=Ui::Work::BrightnessRead;timer_display();settings_panel::set_available(false);
 try{ui.worker=std::thread([saved=std::move(saved)]() mutable {
  Ui::WorkResult r;r.saved=std::move(saved);
  try{ComSession com;r.ec_observed=read_keyboard().brightness;}catch(...){}
  ui.result=std::move(r);
 });}catch(...){ui.work=Ui::Work::Idle;timer_display();settings_panel::set_available(!ui.close_pending);arm_rgb(h);throw;}
}
void sync_settings(){
 settings_panel::set_available(!ui.busy()&&!ui.close_pending);
 if(ui.hardware_page&&!ui.close_pending&&!IsIconic(GetParent(ui.modules[0]))&&!ui.busy()&&!ui.timer_requested){ui.timer_requested=true;try{start_timer(GetParent(ui.modules[0]),{});}catch(...){ui.timer_requested=false;throw;}}
 if(ui.brightness_pending&&rgb_visible()&&ui.page==0&&!ui.close_pending&&!IsIconic(GetParent(ui.modules[0]))&&!ui.busy()&&!ui.edits.pending())start_brightness(GetParent(ui.modules[0]));
}
void start_timer(HWND h,std::optional<unsigned> requested){
 if(ui.busy()||ui.close_pending)return;
 auto saved=ui.saved;
 KillTimer(h,RGB_DEBOUNCE);ui.work=requested?Ui::Work::TimerWrite:Ui::Work::TimerRead;timer_display();sync_settings();
 try{ui.worker=std::thread([saved=std::move(saved),requested]() mutable {
  Ui::WorkResult result;result.saved=std::move(saved);
  try{ComSession com;OperationLock lock;
   if(requested){try{set_keyboard_timeout(*requested);result.timer_observed=*requested;}catch(...){result.timer_observed=read_keyboard().timeout;}}
   else {auto state=read_keyboard();result.timer_observed=state.timeout;result.ec_observed=state.brightness;}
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
     const auto manual_channel=mask==1?ManualFan::Cpu:mask==2?ManualFan::Gpu:ManualFan::Both;
     if(request->channel>=0&&(old.behavior!=target||!cooling::percent(old.cpu_percent)||!cooling::percent(old.gpu_percent)))throw std::runtime_error("Manual mode no longer confirmed");
     const unsigned c=request->channel==0?request->cpu:cooling::percent(old.cpu_percent)?old.cpu_percent:request->cpu;
     const unsigned g=request->channel==1?request->gpu:cooling::percent(old.gpu_percent)?old.gpu_percent:request->gpu;
     if(old.behavior!=target&&old.behavior!=0x41)set_fans(FanMode::Auto);
     set_manual_fans(manual_channel,c,g);
    }
   }catch(const std::exception& e){result.cooling_error=e.what();}catch(...){result.cooling_error="Unknown fan error";}}
   if(result.fans_read){try{result.fans=read_fans();}catch(const std::exception& e){if(request&&result.cooling_error.empty())result.cooling_error=e.what();}catch(...){if(request&&result.cooling_error.empty())result.cooling_error="Fan readback unavailable";}}
   if(!request&&!full&&sensor_read_allowed(&ui.cooling_sample)){result.channel=channel;try{result.sensor=read_sensor(channel,&ui.cooling_sample);}catch(...){}}
  }catch(const std::exception& e){if(request)result.cooling_error=e.what();}catch(...){if(request)result.cooling_error="Unknown fan error";}ui.result=std::move(result);
 });}catch(...){ui.work=Ui::Work::Idle;cooling_enable(false);sync_settings();timer_display();arm_rgb(h);arm_cooling(h);throw;}
}
void pump_cooling(HWND h){
 if(ui.busy())return;
 if(ui.cooling_pending){auto request=*ui.cooling_pending;ui.cooling_pending.reset();start_cooling(h,request,true);return;}
 if(cooling_visible(h)){const bool full=ui.cooling_initial;ui.cooling_initial=false;if(full){ui.cooling_readings={};ui.cooling.readings(ui.cooling_readings);}start_cooling(h,{},full);}
}
void queue_cooling(HWND h,std::optional<cooling::Request> r){if(!r||!cooling::valid(*r)||!cooling_visible(h)||ui.cooling_pending)return;ui.cooling_pending=r;cooling_enable(true);if(!ui.busy())pump_cooling(h);}
void draw_module(const DRAWITEMSTRUCT& d){int i=static_cast<int>(d.CtlID)-MODULE;bool active=i==(ui.hotkeys_page?3:ui.hardware_page?2:ui.cooling_page?1:0);auto rc=d.rcItem;dark_ui::fill(d.hDC,rc,dark_ui::bg);dark_ui::rounded(d.hDC,rc,px(9),active?RGB(231,242,251):dark_ui::tab,active?dark_ui::outline:dark_ui::line);dark_ui::module_icon(d.hDC,(rc.left+rc.right)/2,rc.top+px(17),px(24),i,active?dark_ui::blue:dark_ui::fg,active?RGB(231,242,251):dark_ui::tab);wchar_t text[64]{};GetWindowTextW(d.hwndItem,text,64);rc.top+=px(31);dark_ui::label(d.hDC,d.hwndItem,text,rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(d.itemState&ODS_FOCUS){InflateRect(&rc,-px(3),-px(2));DrawFocusRect(d.hDC,&rc);}}
// Only the normal close path writes preferences, after all workers and queued edits.
void finish_close(HWND h){
 if(ui.cooling_pending&&!ui.busy()){pump_cooling(h);if(ui.busy())return;}
 flush_rgb(h,true);if(ui.busy())return;
 if(ui.hotkeys.worker_handle())return;
 const bool changed=rgb::preferences_changed(ui.initial,ui.saved);
 if(!changed&&ui.initial_position==ui.position){DestroyWindow(h);return;}
 // File replacement is atomic; position and RGB share the existing temporary save worker.
 ui.work=Ui::Work::SaveRgb;
 try{ui.worker=std::thread([saved=ui.saved,pos=ui.position,changed]{
  Ui::WorkResult r;try{preferences_store::save_gui(saved,pos,changed);r.save_ok=true;}catch(...){}ui.result=std::move(r);
 });}catch(...){ui.work=Ui::Work::Idle;throw;}

}
void finish_work(HWND h){
 if(!ui.worker.joinable())return;
 ui.worker.join();auto work=ui.work;auto result=std::move(ui.result);ui.work=Ui::Work::Idle;
 if(work==Ui::Work::SaveRgb){if(!result.save_ok)throw std::runtime_error("Preferences not saved");DestroyWindow(h);return;}
 if(work==Ui::Work::CoolingRead||work==Ui::Work::CoolingWrite){
  if(result.fans_read&&(work==Ui::Work::CoolingWrite||sensor_read_allowed(&ui.cooling_sample)))ui.cooling.observe(result.fans,work==Ui::Work::CoolingWrite);if(cooling_visible(h)&&sensor_read_allowed(&ui.cooling_sample)&&result.channel){update_sensor(ui.cooling_readings,*result.channel,result.sensor);ui.next_channel=next_sensor(*result.channel);ui.cooling.readings(ui.cooling_readings);}ui.cooling_sample.store(false,std::memory_order_release);cooling_enable(ui.cooling_pending.has_value());if(cooling_visible(h))fit_window(h);
 }else ui.saved=std::move(result.saved);
 if(work==Ui::Work::RGBBatch){
  for(auto c:ui.modules)EnableWindow(c,TRUE);
  if(result.batch_ok){if(result.all_saved){ui.initial=ui.saved;hotkeys_host::reload_preferences();}ui.failed_rgb=0;ui.applied_rgb=0;for(size_t i=0;i<3;++i)if(ui.saved.devices[i].active)ui.applied_rgb|=1u<<i;populate(ui.saved);if(!ui.hotkeys_page&&!ui.hardware_page&&!ui.cooling_page)page_display();else sync_rgb_actions();}
  else {ui.failed_rgb=7;sync_rgb_actions();if(!ui.close_pending)MessageBoxW(h,L"No se pudo completar la operación. Se conservaron las preferencias anteriores; el estado físico RGB puede haber cambiado parcialmente.",L"Iluminación",MB_OK|MB_ICONWARNING);}
  rgb_title(h);
 }else if(work==Ui::Work::RGB){ui.failed_rgb=(ui.failed_rgb&~result.succeeded)|result.failed;ui.applied_rgb=(ui.applied_rgb|result.succeeded)&~result.failed;rgb_title(h);}
 else if(work==Ui::Work::TimerRead||work==Ui::Work::TimerWrite){ui.timer_state=result.timer_observed;if(work==Ui::Work::TimerRead){ui.ec_brightness=result.ec_observed;}}
 else if(work==Ui::Work::BrightnessRead){ui.ec_brightness=result.ec_observed;if(ui.ec_brightness&&rgb::native_keyboard_brightness(*ui.ec_brightness)&&!ui.saved.muted&&!ui.edits.pending()&&!ui.close_pending&&rgb_visible()&&ui.page==0&&!GetCapture()&&GetFocus()!=ui.keyboard.brightness_value){UiUpdate update;slider_set(ui.keyboard.brightness,*ui.ec_brightness);row_values(ui.keyboard);if(auto active=ui.saved.devices[0].active){auto m=rgb::remembered(ui.saved,LedTarget::Keyboard,*active);m.brightness=*ui.ec_brightness;rgb::remember(ui.saved,LedTarget::Keyboard,m,true);}}}
 if(work==Ui::Work::RGB||work==Ui::Work::RGBBatch){ui.ec_brightness.reset();if(rgb_visible()&&ui.page==0)ui.brightness_pending=true;}
 timer_display();
 if(ui.close_pending){finish_close(h);}else {sync_settings();arm_rgb(h);if(ui.cooling_pending&&!ui.busy())pump_cooling(h);else arm_cooling(h);}
 if(work==Ui::Work::CoolingWrite&&!result.cooling_error.empty()&&!ui.close_pending&&cooling_visible(h)){
  const auto& e=result.cooling_error;
  const wchar_t* reason=nullptr;
  if(e=="AC and >=50% battery required; use original charger")reason=L"Conecta el cargador y asegúrate de tener al menos 50 % de batería.";
  else if(e=="CPU temperature guard"||e=="GPU temperature guard")reason=L"Temperatura fuera del margen permitido o lectura de CPU no disponible.";
  else if(e=="Profile changed")reason=L"El perfil cambió durante la operación.";
  else if(e=="Fan behavior changed"||e=="Manual mode no longer confirmed")reason=L"El modo de ventiladores cambió. Selecciónalo nuevamente.";
  else if(e=="Manual fan failed and AUTO recovery not confirmed; restore AUTO immediately")reason=L"No se confirmó la recuperación a Automático. Restablece Automático de inmediato.";
  else if(e=="Fan readback mismatch; inspect and restore AUTO"||e=="Manual fan readback mismatch")reason=L"El firmware no confirmó el modo solicitado. Comprueba el estado y restablece Automático si es necesario.";
  std::wstring message=L"No se pudo aplicar el cambio de refrigeración.\n\n";
  if(reason)message+=reason;else{message+=L"Detalle: ";message.append(e.begin(),e.end());}
  MessageBoxW(h,message.c_str(),L"Refrigeración",MB_OK|MB_ICONWARNING);
 }
}
void draw_timer(const DRAWITEMSTRUCT& d){
 const auto value=rgb::timer_switch_value(ui.timer_state,false);
 dark_ui::toggle(d,value.value_or(false),value.has_value());
}
void show_page(HWND h,int module,int page);
void make_ui(HWND h){
 ui.font=CreateFontW(-px(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 ui.heading=CreateFontW(-px(14),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 ui.credits_small=CreateFontW(-px(11),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 if(!ui.font||!ui.heading||!ui.credits_small)throw std::runtime_error("Cannot create font");
 control(h,L"STATIC",L"V" PREDATOR_VERSION_W L" · PHN16-73",0,16,9,400,18);
 auto credits=control(h,L"BUTTON",L"Créditos",WS_TABSTOP,424,4,80,24,CREDITS);
 SendMessageW(credits,WM_SETFONT,reinterpret_cast<WPARAM>(ui.credits_small),TRUE);
 control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,61-settings::layout::header_reduction,488,2);
 const wchar_t* modules[]={L"Iluminación",L"Refrigeración",L"Sistema",L"Rendimiento"};
 for(int i:{3,1,0,2}){const int pos=i==3?0:i==1?1:i==0?2:3;ui.modules[i]=control(h,L"BUTTON",modules[i],BS_OWNERDRAW|WS_TABSTOP,16+123*pos,69-settings::layout::header_reduction,119,54,MODULE+i); }
 ui.collect_rgb_controls=true;
 ui.devices=control(h,WC_TABCONTROLW,L"",WS_TABSTOP|WS_CLIPSIBLINGS|TCS_FIXEDWIDTH,16,settings::layout::devices_y,488,34,DEVICES);
 for(auto n:{L"Teclado",L"Botón de perfiles",L"Logotipo exterior"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(n);if(TabCtrl_InsertItem(ui.devices,TabCtrl_GetItemCount(ui.devices),&item)==-1)throw std::runtime_error("Cannot create device tab");}
 TabCtrl_SetCurSel(ui.devices,0);TabCtrl_SetItemSize(ui.devices,px(160),px(30));
 ui.collect_rgb_controls=true;
 ui.rgb_divider=control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,273,488,2);
 ui.effect_label=control(h,L"STATIC",L"Efecto",0,16,109,244,18);
 ui.speed_label=control(h,L"STATIC",L"Velocidad",0,16,161,244,18);
 ui.brightness_label=control(h,L"STATIC",L"Brillo (%)",0,16,211,370,18);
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
 // General RGB switch belongs above the device selector.
 control(h,L"STATIC",L"Iluminación general",0,16,settings::layout::rgb_actions_y+5,405,23);
 ui.rgb_power=control(h,L"BUTTON",L"Iluminación general",BS_OWNERDRAW|WS_TABSTOP,460,settings::layout::rgb_actions_y,44,30,RGB_POWER);
 ui.collect_rgb_controls=false;
 ui.cooling.create(h,ui.font,ui.dpi,settings::layout::panel_top);
 ui.hotkeys.create(h,ui.font,ui.heading,ui.dpi,settings::layout::panel_top);
 auto panel=settings_panel::create(h,ui.font,ui.dpi);
 control(panel,L"STATIC",L"Apagar teclado tras 30 s de inactividad",0,16,settings::layout::timer_y,410,24);
 ui.timer=control(panel,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,456,settings::layout::timer_y-5,48,30,TIMER_SWITCH);
 visible(ui.timer,false);EnableWindow(ui.timer,FALSE);
 auto stored=preferences_store::load();ui.saved=stored.lighting;ui.initial=ui.saved;ui.initial_position=stored.window;populate(ui.saved);
 page_display();
 ui.ready=true;
 show_page(h,3,0);
 // Hardware settings and keyboard timeout are read on first opening System.
 sync_settings();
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
 const bool entering_keyboard=module==0&&page==0&&(!rgb_visible()||ui.page!=0);
 if(entering_keyboard){ui.ec_brightness.reset();ui.brightness_pending=true;}else if(module!=0||page!=0)ui.brightness_pending=false;
 if(module!=2&&ui.hardware_page){scroll_system(h,0);ui.system_scroll=0;}
 if(module!=1)stop_cooling(h);
 {UiUpdate update;ui.hardware_page=module==2;ui.cooling_page=module==1;ui.hotkeys_page=module==3;
  ui.hotkeys.show(ui.hotkeys_page);
  settings_panel::show(ui.hardware_page&&!IsIconic(h));ui.cooling.show(ui.cooling_page);
  for(auto child:ui.rgb_controls)visible(child,module==0);
  if(module==0){ui.page=page;page_display();}else fit_window(h);
  for(auto c:ui.modules)InvalidateRect(c,nullptr,FALSE);
 }
 KillTimer(h,BRIGHTNESS_TICK);if(module==0&&page==0)SetTimer(h,BRIGHTNESS_TICK,1500,nullptr);sync_battery_events(h);timer_display();sync_settings();
 if(entering_cooling){ui.cooling_initial=true;ui.cooling.observe({});ui.cooling_readings={};ui.cooling.readings(ui.cooling_readings);cooling_enable(true);arm_cooling(h,1);}else if(!ui.cooling_page)stop_cooling(h);
 fit_window(h);
 RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){try{switch(msg){
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);
 case WM_CREATE:make_ui(h);return 0;
 case WM_ACTIVATEAPP:if(!w){close_credits();KillTimer(h,BRIGHTNESS_TICK);}else if(ui.ready&&rgb_visible()&&ui.page==0&&!ui.close_pending){SetTimer(h,BRIGHTNESS_TICK,1500,nullptr);ui.brightness_pending=true;sync_settings();}break;
 case WM_MOVE:close_credits();remember_position(h);break;
 case WM_PAINT:if(ui.hotkeys_page){PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);ui.hotkeys.paint(dc);EndPaint(h,&ps);return 0;}break;
 case hotkeys_host::state_message:ui.hotkeys.state_changed();return 0;
 case hotkeys_host::profile_message:if(!ui.close_pending)ui.hotkeys.refresh();return 0;
 case WM_VSCROLL:if(!l&&ui.hardware_page){SCROLLINFO si{sizeof(si),SIF_TRACKPOS};GetScrollInfo(h,SB_VERT,&si);int pos=ui.system_scroll;switch(LOWORD(w)){case SB_LINEUP:pos-=px(24);break;case SB_LINEDOWN:pos+=px(24);break;case SB_PAGEUP:pos-=ui.system_viewport;break;case SB_PAGEDOWN:pos+=ui.system_viewport;break;case SB_THUMBTRACK:case SB_THUMBPOSITION:pos=si.nTrackPos;break;case SB_TOP:pos=0;break;case SB_BOTTOM:pos=ui.system_content;break;default:return 0;}scroll_system(h,pos);return 0;}break;
 case WM_MOUSEWHEEL:if(ui.hardware_page&&ui.system_content>ui.system_viewport){scroll_system(h,ui.system_scroll-MulDiv(GET_WHEEL_DELTA_WPARAM(w),px(72),WHEEL_DELTA));return 0;}break;
 case WM_EXITSIZEMOVE:case WM_DISPLAYCHANGE:if(ui.ready)fit_window(h);break;
 case WM_SIZE:close_credits();if(ui.ready&&!ui.fitting){if(w==SIZE_MINIMIZED){KillTimer(h,BRIGHTNESS_TICK);ui.hotkeys.visible(false);stop_cooling(h);if(ui.hardware_page)settings_panel::show(false);stop_battery_events(h);}else{if(ui.hotkeys_page)ui.hotkeys.visible(true);if(ui.hardware_page){settings_panel::show(true);sync_battery_events(h);sync_settings();}if(ui.cooling_page&&IsIconic(h)==FALSE&&ui.cooling_initial){arm_cooling(h);}}}break;
 case WM_SHOWWINDOW:if(!w)close_credits();if(ui.ready){ui.hotkeys.visible(w!=0);if(!w){KillTimer(h,BRIGHTNESS_TICK);stop_cooling(h);}else if(ui.cooling_page)arm_cooling(h);}break;
 case WM_POWERBROADCAST:{
  bool refresh=w==PBT_APMPOWERSTATUSCHANGE||w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND;
  if(w==PBT_POWERSETTINGCHANGE&&l){const auto* data=reinterpret_cast<const POWERBROADCAST_SETTING*>(l);
   refresh=IsEqualGUID(data->PowerSetting,acdc_source)||IsEqualGUID(data->PowerSetting,battery_percent);}
  if(refresh&&ui.hotkeys_page&&!ui.close_pending)ui.hotkeys.refresh();
  if(refresh&&battery_visible()){
   // One shot: give the battery driver time to publish the changed state.
   if(!SetTimer(h,BATTERY_DEBOUNCE,500,nullptr))settings_panel::refresh_battery();
  }
  return TRUE;
 }
 case settings_panel::layout_changed_message:if(ui.hardware_page||ui.hotkeys_page){ui.system_scroll=0;fit_window(h);}sync_battery_events(h);return 0;
 case settings_panel::work_started_message:KillTimer(h,RGB_DEBOUNCE);timer_display();return 0;
 case WM_TIMER:if(w==BRIGHTNESS_TICK){if(ui.ready&&rgb_visible()&&ui.page==0&&!ui.close_pending&&IsWindowVisible(h)&&!IsIconic(h)&&GetForegroundWindow()==h&&!ui.busy()&&!ui.edits.pending()&&!GetCapture()&&GetFocus()!=ui.keyboard.brightness_value){ui.brightness_pending=true;sync_settings();}return 0;}if(w==COOLING_TICK){if(!ui.cooling_due)return 0;const auto now=GetTickCount64();if(now<ui.cooling_due)return 0;KillTimer(h,COOLING_TICK);ui.cooling_due=0;if(cooling_visible(h)){if(ui.busy()||ui.edits.pending())arm_cooling(h);else pump_cooling(h);}return 0;}if(w==RGB_DEBOUNCE){flush_rgb(h);return 0;}
  if(w==BATTERY_DEBOUNCE){KillTimer(h,BATTERY_DEBOUNCE);if(battery_visible())settings_panel::refresh_battery();return 0;}break;
 case WM_NOTIFY:{if(!ui.ready||ui.updating||ui.close_pending)break;auto header=reinterpret_cast<NMHDR*>(l);if(header&&header->hwndFrom==ui.devices&&header->code==TCN_SELCHANGE){int page=TabCtrl_GetCurSel(ui.devices);if(page>=0&&page<3)show_page(h,0,page);return 0;}if(header&&header->hwndFrom==ui.cooling.modes&&header->code==TCN_SELCHANGE){queue_cooling(h,ui.cooling.request_mode());return 0;}break;}
 case WM_HSCROLL:{auto slider=reinterpret_cast<HWND>(l);if(slider==ui.cooling.sliders[0]||slider==ui.cooling.sliders[1]){const auto code=LOWORD(w);queue_cooling(h,ui.cooling.request_speed(slider,false,code!=TB_THUMBTRACK));return 0;}int page=slider_page(slider);if(ui.ready&&!ui.updating&&!ui.close_pending&&page>=0&&IsWindowEnabled(slider)){auto& r=page==0?ui.keyboard:ui.aux[page-1];bool speed=slider==r.speed;auto& last=speed?r.last_speed:r.last_brightness;int next=slider_pos(slider);if(next!=last){last=next;set_num(speed?r.speed_value:r.brightness_value,static_cast<unsigned>(next));queue_rgb(h,page,!speed);}}return 0;}
 case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);if(d.CtlType==ODT_COMBOBOX){dark_ui::draw_combo_item(d);return TRUE;}int id=static_cast<int>(d.CtlID);if(id>=MODULE&&id<MODULE+4){draw_module(d);return TRUE;}if(ui.hotkeys.draw(d))return TRUE;if(id==TIMER_SWITCH){draw_timer(d);return TRUE;}if(id==RGB_POWER){dark_ui::toggle(d,!ui.saved.muted);return TRUE;}if(id>=PICK_ZONE&&id<PICK_ZONE+4){draw_color(d,ui.zone_color[id-PICK_ZONE]);return TRUE;}if(id>=PICK_AUX&&id<PICK_AUX+2){draw_color(d,ui.aux[id-PICK_AUX].color);return TRUE;}break;}
 case WM_SYSCOMMAND:if((w&0xfff0)==SC_MINIMIZE){PostMessageW(h,WM_CLOSE,0,0);return 0;}break;
 case WM_CLOSE:close_credits();KillTimer(h,BRIGHTNESS_TICK);if(ui.close_pending)return 0;remember_position(h);commit_number(h,GetFocus());commit_color(h,GetFocus(),true);queue_cooling(h,ui.cooling.request_speed(GetFocus(),true,true));ui.close_pending=true;ui.hotkeys.close();stop_cooling(h);settings_panel::begin_close();stop_battery_events(h);KillTimer(h,RGB_DEBOUNCE);EnableWindow(h,FALSE);SetWindowTextW(h,L"PredatorSense Native — finalizando…");finish_close(h);return 0;
 case WM_COMMAND:{int id=LOWORD(w);auto code=HIWORD(w);auto source=reinterpret_cast<HWND>(l);
  if(!ui.ready||ui.updating||ui.close_pending)return 0;
  
  
  if(id==CREDITS&&code==BN_CLICKED&&source==GetDlgItem(h,CREDITS)){toggle_credits(h,source);return 0;}
  if(code==BN_CLICKED)close_credits();
  if(id==RGB_POWER&&code==BN_CLICKED){toggle_rgb_power(h);return 0;}
  if(id>=settings_panel::prefs_first_id&&id<settings_panel::prefs_first_id+3&&code==BN_CLICKED){general_preferences(h,id-settings_panel::prefs_first_id+1);return 0;}
  if(ui.hotkeys.command(id,code))return 0;
  if(code==EN_KILLFOCUS){if(ui.cooling.index(source)>=0){queue_cooling(h,ui.cooling.request_speed(source,true,true));return 0;}if(numeric_page(source)>=0)commit_number(h,source);else commit_color(h,source,true);return 0;}
  if(code==EN_CHANGE){commit_color(h,source,false);return 0;}
  if(id>=200&&id<=202&&code==CBN_SELCHANGE){switch_mode(id-200);page_display();queue_rgb(h,id-200);return 0;}
  if(code==CBN_SELCHANGE&&source==ui.keyboard.direction){queue_rgb(h,0);return 0;}
  if(code==BN_CLICKED){if(id>=cooling_panel::auto_id&&id<cooling_panel::auto_id+2&&source==ui.cooling.autos[id-cooling_panel::auto_id]){queue_cooling(h,ui.cooling.request_auto(id-cooling_panel::auto_id));return 0;}if(id>=MODULE&&id<MODULE+4){show_page(h,id-MODULE,ui.page);return 0;}if(id>=PICK_ZONE&&id<PICK_ZONE+4){choose_color(h,ui.zone_color[id-PICK_ZONE]);return 0;}if(id>=PICK_AUX&&id<PICK_AUX+2){choose_color(h,ui.aux[id-PICK_AUX].color);return 0;}}
  if(id==TIMER_SWITCH&&code==BN_CLICKED&&source==ui.timer&&ui.hardware_page&&!ui.busy()){if(auto requested=rgb::timer_switch_request(ui.timer_state,false))start_timer(h,requested);return 0;}break;}
 case WM_DESTROY:close_credits();KillTimer(h,BRIGHTNESS_TICK);ui.hotkeys.close();stop_cooling(h);ui.ready=false;ui.close_pending=true;stop_battery_events(h);KillTimer(h,RGB_DEBOUNCE);PostQuitMessage(0);return 0;
 }}catch(const std::exception&){if(msg==WM_CREATE)return -1;if(ui.close_pending){ui.close_pending=false;settings_panel::cancel_close();EnableWindow(h,TRUE);if(ui.hotkeys_page)ui.hotkeys.show(true);timer_display();sync_battery_events(h);sync_settings();}SetWindowTextW(h,L"PredatorSense Native — operación sin guardar");return 0;}return DefWindowProcW(h,msg,w,l);}
int gui(HINSTANCE inst){Handle gate{CreateMutexW(nullptr,FALSE,L"Local\\PredatorSettings_GUI_PHN16_73")};if(!gate.h)throw std::runtime_error("Cannot create instance gate");if(GetLastError()==ERROR_ALREADY_EXISTS){if(auto h=FindWindowW(L"PredatorSettings.Native",nullptr))predator::restore_window(h);return 0;}ui.dpi=static_cast<int>(GetDpiForSystem());WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(101));wc.hbrBackground=dark_ui::brush();wc.lpszClassName=L"PredatorSettings.Native";if(!RegisterClassW(&wc))throw std::runtime_error("RegisterClass failed");RECT rect{0,0,px(settings::layout::width),px(settings::layout::rgb_layout(false,false,true).height)};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;AdjustWindowRectEx(&rect,style,FALSE,WS_EX_TOOLWINDOW);HWND h=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"PredatorSense Native",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,inst,nullptr);if(!h){if(ui.worker.joinable())ui.worker.join();settings_panel::join();ui.hotkeys.join_for_shutdown();if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);if(ui.credits_small)DeleteObject(ui.credits_small);return 2;}
 const BOOL dark=FALSE; (void)DwmSetWindowAttribute(h,20,&dark,sizeof(dark));
 const COLORREF caption=dark_ui::field,caption_text=dark_ui::fg; (void)DwmSetWindowAttribute(h,35,&caption,sizeof(caption)); (void)DwmSetWindowAttribute(h,36,&caption_text,sizeof(caption_text));
 const DWM_WINDOW_CORNER_PREFERENCE corner=DWMWCP_ROUND;
 (void)DwmSetWindowAttribute(h,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
 const bool resident_started=hotkeys_host::start();restore_position(h);fit_window(h);ShowWindow(h,SW_SHOW);predator::restore_window(h);if(!resident_started)MessageBoxW(h,L"No se pudo iniciar PredatorHotkeys. Revisa la instalación.",L"PredatorSense Native",MB_OK|MB_ICONWARNING);MSG m{};int exit_code=0;
 // Wait for either a native thread to finish or a window message. No polling
 // and no posted completion; results are read only after join.
 for(;;){HANDLE handles[3]{};int kinds[3]{};DWORD count=0;
  if(ui.worker.joinable()){handles[count]=ui.worker.native_handle();kinds[count++]=0;}
  if(auto worker=settings_panel::worker_handle()){handles[count]=worker;kinds[count++]=1;}
  if(auto worker=ui.hotkeys.worker_handle()){handles[count]=worker;kinds[count++]=2;}
  auto wait=MsgWaitForMultipleObjectsEx(count,handles,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  if(wait>=WAIT_OBJECT_0&&wait<WAIT_OBJECT_0+count){try{
   const int kind=kinds[wait-WAIT_OBJECT_0];
   if(kind==0)finish_work(h);
   else {if(kind==1)settings_panel::finish();else ui.hotkeys.done();timer_display();
    if(ui.close_pending)finish_close(h);else{sync_settings();arm_rgb(h);if(ui.cooling_pending&&!ui.busy())pump_cooling(h);else arm_cooling(h);}}
  }catch(const std::exception&){ui.close_pending=false;settings_panel::cancel_close();EnableWindow(h,TRUE);if(ui.hotkeys_page)ui.hotkeys.show(true);timer_display();sync_battery_events(h);sync_settings();SetWindowTextW(h,L"PredatorSense Native — operación sin guardar");}continue;}
  if(wait!=WAIT_OBJECT_0+count){exit_code=2;break;}
  if(!PeekMessageW(&m,nullptr,0,0,PM_REMOVE))continue;

  if(ui.credits_popup){
   if(m.message==WM_KEYDOWN&&m.wParam==VK_ESCAPE){close_credits();continue;}
   if(m.message==WM_KEYDOWN&&m.wParam==VK_TAB)close_credits();
   if(m.message==WM_LBUTTONDOWN||m.message==WM_RBUTTONDOWN||m.message==WM_MBUTTONDOWN||m.message==WM_NCLBUTTONDOWN){
    if(m.hwnd!=ui.credits_popup&&!IsChild(ui.credits_popup,m.hwnd)&&m.hwnd!=GetDlgItem(h,CREDITS))close_credits();
   }
  }
  if(m.message==WM_QUIT){exit_code=static_cast<int>(m.wParam);break;}
  if(m.message==WM_KEYDOWN&&m.wParam==VK_RETURN&&ui.cooling.index(m.hwnd)>=0){queue_cooling(h,ui.cooling.request_speed(m.hwnd,true,true));continue;}
  if(m.message==WM_KEYDOWN&&m.wParam==VK_RETURN&&(numeric_page(m.hwnd)>=0||color_index(m.hwnd)>=0)){
   try{if(numeric_page(m.hwnd)>=0)commit_number(h,m.hwnd);else commit_color(h,m.hwnd,true);}catch(const std::exception&){SetWindowTextW(h,L"PredatorSense Native — operación sin guardar");}continue;
  }
  const auto previous_focus=GetFocus();
  if(!IsDialogMessageW(h,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
  // Tab navigation must reveal a focused control in the scrolled System panel.
  if(ui.ready&&ui.hardware_page&&ui.system_content>ui.system_viewport&&previous_focus!=GetFocus()){
   auto focus=GetFocus(),panel=settings_panel::window();
   if(focus&&panel&&IsChild(panel,focus)){RECT r{};GetWindowRect(focus,&r);MapWindowPoints(HWND_DESKTOP,h,reinterpret_cast<POINT*>(&r),2);RECT c{};GetClientRect(h,&c);
    if(r.top<px(settings::layout::panel_top))scroll_system(h,ui.system_scroll+r.top-px(settings::layout::panel_top));
    else if(r.bottom>c.bottom)scroll_system(h,ui.system_scroll+r.bottom-c.bottom);
   }
  }
 }
 if(ui.worker.joinable())ui.worker.join();settings_panel::join();ui.hotkeys.join_for_shutdown();if(IsWindow(h))DestroyWindow(h);if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);if(ui.credits_small)DeleteObject(ui.credits_small);return exit_code;}
}
// Temporary, on-demand EC readback; no RGB or timer writes.
int keyboard_info(){try{auto state=predator::read_keyboard();auto msg=L"Brillo EC: "+std::to_wstring(state.brightness)+L" %\nTemporizador: "+std::to_wstring(state.timeout)+L" s\nEstado: "+std::to_wstring(state.state);MessageBoxW(nullptr,msg.c_str(),L"PredatorSense Native — diagnóstico de teclado",MB_OK|MB_ICONINFORMATION);return 0;}catch(...){MessageBoxW(nullptr,L"No se pudo leer el teclado.",L"PredatorSense Native",MB_OK|MB_ICONWARNING);return 2;}}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int){try{int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(!args)return 2;std::wstring mode=argc==2?args[1]:L"";bool valid=argc==1||(argc==2&&(mode==L"--restore"||mode==L"--restore-aux"||mode==L"--hotkeys"||mode==L"--stop-hotkeys"||mode==L"--keyboard-info"));LocalFree(args);if(!valid)return 2;SetProcessDPIAware();if(mode==L"--hotkeys")return hotkeys_host::run(inst);if(mode==L"--stop-hotkeys")return hotkeys_host::stop()?0:2;if(mode==L"--keyboard-info")return keyboard_info();ui.file=preferences_store::path();if(mode==L"--restore")return restore();if(mode==L"--restore-aux")return restore_aux();INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_STANDARD_CLASSES|ICC_BAR_CLASSES|ICC_TAB_CLASSES|ICC_UPDOWN_CLASS};InitCommonControlsEx(&icc);return gui(inst);}catch(...){return 2;}}
