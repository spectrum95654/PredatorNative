#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <algorithm>
#include <cwchar>
#include <optional>
#include <string>
#include <thread>
#include <stdexcept>
#include <utility>
#include <vector>
#include "settings_model.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#include "predator/mux.hpp"
#include "predator/battery.hpp"
#include "predator/usb.hpp"
#include "predator/display.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
using namespace predator;
using settings::Field;
namespace settings_panel {
namespace {
constexpr int SELECT=100, BATTERY_EXPAND=150, COOLING_INTERVAL=151;
constexpr int INITIAL_READ=-1, BATTERY_READ=-2;
constexpr std::array<const wchar_t*,settings::layout::telemetry_count> battery_names{L"Nivel de carga",L"Salud de batería",L"Desgaste",L"Ciclos de batería",L"Temperatura de batería",L"Capacidad de diseño",L"Capacidad máxima actual",L"Energía restante",L"Tensión",L"Corriente",L"Potencia de carga / descarga",L"Estado / alimentación",L"Fabricante"};
constexpr std::array<const wchar_t*,settings::count> names{L"Modo gráfico (MUX)",L"Límite de carga al 80 %",L"Carga USB apagado",L"Overdrive LCD",L"Animación de arranque (POST)"};
constexpr const wchar_t* mux_choices[]={L"Optimus",L"Solo NVIDIA",L"Automático"};
constexpr const wchar_t* battery_choices[]={L"100 %",L"80 %"};
constexpr const wchar_t* usb_choices[]={L"Desactivada",L"Hasta 10 % de batería",L"Hasta 20 % de batería",L"Hasta 30 % de batería"};
constexpr const wchar_t* display_choices[]={L"Desactivado",L"Activado"};
struct State {std::optional<int> value;bool writable=false;};
struct Result {std::array<State,settings::count> state{};std::array<std::wstring,settings::layout::telemetry_count> telemetry{};};
struct Row {HWND selection{};};
struct Ui {
 std::array<Row,settings::count> rows{};HWND battery_button{},interval{};int interval_index=1;std::array<HWND,settings::layout::telemetry_count> values{};std::vector<HWND> battery_children;HFONT font{};int dpi=96;HWND panel{};
 std::thread worker;Result result{},shown{};int task=-1;bool ready=false,closing=false,available=false,active=false,initial_started=false,expanded=false;
 settings::BatteryRefresh refresh;
 bool busy()const noexcept{return worker.joinable();}
} ui;

int px(int n){return MulDiv(n,ui.dpi,96);}

const wchar_t* choice_name(unsigned i,int v){if(!settings::valid(static_cast<Field>(i),v))return L"Sin verificar";switch(static_cast<Field>(i)){case Field::Mux:return mux_choices[v];case Field::Battery:return battery_choices[v];case Field::Usb:return usb_choices[v];case Field::Overdrive:case Field::PostAnimation:return display_choices[v];}return L"Sin verificar";}
State read_one(Field f){State s;try{switch(f){
 case Field::Mux:{const auto m=read_mux();s.value=settings::mux_index(m.configured);s.writable=m.capabilities==7;break;}
 case Field::Battery:s.value=read_battery_limit().limited()?1:0;s.writable=true;break;
 case Field::Usb:s.value=settings::usb_index(read_usb_charge());s.writable=true;break;
 case Field::Overdrive:s.value=read_overdrive()?1:0;s.writable=true;break;
 case Field::PostAnimation:s.value=read_post_animation()?1:0;s.writable=true;break;
 }}catch(...){s.value.reset();s.writable=false;}return s;}
void write_one(Field f,int v){if(!settings::valid(f,v))throw std::invalid_argument("Invalid setting");switch(f){case Field::Mux:set_mux(settings::mux_mode(v));break;case Field::Battery:set_battery_limit(v==1);break;case Field::Usb:set_usb_charge(settings::usb_mode(v));break;case Field::Overdrive:set_overdrive(v==1);break;case Field::PostAnimation:set_post_animation(v==1);break;}}
std::wstring format_value(double value,const wchar_t* format){wchar_t text[80]{};swprintf_s(text,80,format,value);return text;}
void read_telemetry(Result& r){
 auto& t=r.telemetry;t.fill(L"—");BatteryHealth health{};BatteryTelemetry b{};
 try{health=read_battery_health();}catch(...){}
 try{b=read_battery_telemetry();}catch(...){}
 if(b.designed_mwh&&*b.designed_mwh&&!health.designed_mwh)health.designed_mwh=*b.designed_mwh;
 if(b.full_mwh&&*b.full_mwh&&!health.full_mwh)health.full_mwh=*b.full_mwh;
 if(!health.health_percent&&health.designed_mwh&&*health.designed_mwh&&health.full_mwh)health.health_percent=100.0*static_cast<double>(*health.full_mwh)/static_cast<double>(*health.designed_mwh);
 if(auto level=battery_charge_percent(b))t[0]=format_value(*level,L"%.1f %%");
 if(health.health_percent){t[1]=format_value(*health.health_percent,L"%.1f %%");t[2]=format_value((std::max)(0.0,100.0-*health.health_percent),L"%.1f %%");}
 if(b.cycles)t[3]=std::to_wstring(*b.cycles);
 if(b.temperature_c)t[4]=format_value(*b.temperature_c,L"%.1f °C");
 if(health.designed_mwh)t[5]=format_value(*health.designed_mwh/1000.0,L"%.2f Wh");
 if(health.full_mwh)t[6]=format_value(*health.full_mwh/1000.0,L"%.2f Wh");
 if(b.remaining_mwh)t[7]=format_value(*b.remaining_mwh/1000.0,L"%.2f Wh");
 if(b.voltage_mv)t[8]=format_value(*b.voltage_mv/1000.0,L"%.2f V");
 if(auto current=battery_current_a(b))t[9]=format_value(*current,L"%+.2f A");
 if(b.rate_mw)t[10]=format_value(*b.rate_mw/1000.0,L"%+.2f W");
 if(b.flow)t[11]=*b.flow==BatteryFlow::Charging?L"Cargando":*b.flow==BatteryFlow::Discharging?L"Descargando":L"Sin carga ni descarga";
 if(b.ac_online){if(b.flow)t[11]+=L" / ";else t[11].clear();t[11]+=*b.ac_online?L"CA":L"Sin CA";}
 if(!b.manufacturer.empty())t[12]=b.manufacturer;
}
void run_work(int index,int requested,Result previous){
 Result r=std::move(previous);
 try{ComSession com;OperationLock lock;require_supported_machine();if(index==INITIAL_READ){
  for(unsigned i=0;i<settings::count;++i)r.state[i]=read_one(static_cast<Field>(i));
 }else if(index==BATTERY_READ){
  read_telemetry(r);
 }else{
  const auto f=static_cast<Field>(index);const auto i=static_cast<unsigned>(index);
  auto before=read_one(f);r.state[i]=before;
  if(before.value&&before.writable&&*before.value!=requested){
   try{write_one(f,requested);}catch(...){}
   r.state[i]=read_one(f);
  }
 }}catch(...){if(index==INITIAL_READ){for(auto& s:r.state)s=State{};r.telemetry.fill(L"—");}else if(index==BATTERY_READ){r.telemetry.fill(L"—");}else r.state[static_cast<unsigned>(index)]=State{};}
 ui.result=std::move(r);
}
HWND control(HWND h,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0,DWORD ex=0){auto c=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(height),h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!c)throw std::runtime_error("CreateWindowExW failed");SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(ui.font),TRUE);dark_ui::attach(c,cls,style);return c;}
int selected(unsigned i){return static_cast<int>(SendMessageW(ui.rows[i].selection,CB_GETCURSEL,0,0));}
bool is_switch(unsigned i){return i==1||i==3||i==4;}
void enable_controls(){
 const bool blocked=ui.busy()||ui.closing||!ui.available||!ui.active;
 for(unsigned i=0;i<settings::count;++i){auto& row=ui.rows[i];const auto& state=ui.shown.state[i];const bool known=state.value.has_value();
  ShowWindow(row.selection,known?SW_SHOW:SW_HIDE);EnableWindow(row.selection,known&&!blocked&&state.writable);
 }
}
void populate(int index){if(index!=BATTERY_READ)for(unsigned i=0;i<settings::count;++i){if(index>=0&&static_cast<unsigned>(index)!=i)continue;const auto& state=ui.shown.state[i];auto c=ui.rows[i].selection;if(is_switch(i)){SetWindowTextW(c,state.value?choice_name(i,*state.value):L"");InvalidateRect(c,nullptr,TRUE);}else SendMessageW(c,CB_SETCURSEL,state.value?*state.value:-1,0);}for(unsigned i=0;i<ui.values.size();++i)SetWindowTextW(ui.values[i],ui.shown.telemetry[i].empty()?L"—":ui.shown.telemetry[i].c_str());}
void draw_switch(const DRAWITEMSTRUCT& d){
 auto dc=d.hDC;int dc_state=SaveDC(dc);auto rc=d.rcItem;FillRect(dc,&rc,dark_ui::brush());const auto v=ui.shown.state[d.CtlID-SELECT].value;if(!v){if(dc_state)RestoreDC(dc,dc_state);return;}
 bool on=*v!=0,disabled=(d.itemState&ODS_DISABLED)!=0;SetDCBrushColor(dc,(on&&!disabled?dark_ui::blue:dark_ui::line));auto old=SelectObject(dc,GetStockObject(DC_BRUSH));auto pen=SelectObject(dc,GetStockObject(NULL_PEN));int x=rc.left+px(4),y=rc.top+px(5),w=px(36),ht=px(20);RoundRect(dc,x,y,x+w,y+ht,ht,ht);SetDCBrushColor(dc,dark_ui::white);int k=on?x+w-px(16):x+px(4);Ellipse(dc,k,y+px(4),k+px(12),y+px(16));SelectObject(dc,old);SelectObject(dc,pen);if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&d.rcItem);if(dc_state)RestoreDC(dc,dc_state);
}

void start(int index,int requested=0){if(ui.busy()||ui.closing||!ui.available||(index>=0&&!ui.active)||(index==BATTERY_READ&&(!ui.active||!ui.expanded)))return;if(index>=0){if(index>=static_cast<int>(settings::count))return;const auto& s=ui.shown.state[static_cast<unsigned>(index)];if(!settings::can_apply(static_cast<Field>(index),s.value,requested,false,s.writable))return;}ui.task=index;ui.worker=std::thread(run_work,index,requested,ui.shown);if(index>=0)populate(index);enable_controls();SendMessageW(GetParent(ui.panel),work_started_message,0,0);}
void finish_impl(){ui.worker.join();ui.shown=std::move(ui.result);const int index=ui.task;ui.task=-1;if(ui.closing)return;populate(index);enable_controls();}
void draw_battery_header(const DRAWITEMSTRUCT& d){
 auto rc=d.rcItem;auto dc=d.hDC;dark_ui::fill(dc,rc,dark_ui::bg);dark_ui::rounded(dc,rc,px(9),dark_ui::tab,(d.itemState&ODS_FOCUS)?dark_ui::outline:dark_ui::line);
 RECT text=rc;text.left+=px(10);text.right-=px(26);dark_ui::label(dc,d.hwndItem,L"Batería",text,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
 int x=rc.right-px(15),y=(rc.top+rc.bottom)/2,delta=ui.expanded?-px(3):px(3);auto old=SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,dark_ui::fg);MoveToEx(dc,x-px(4),y-delta,nullptr);LineTo(dc,x,y+delta);LineTo(dc,x+px(4),y-delta);SelectObject(dc,old);
}
void maybe_read();
void toggle_battery(HWND h){
 ui.expanded=!ui.expanded;
 SetWindowTextW(ui.battery_button,ui.expanded?L"Batería (contraer)":L"Batería (expandir)");
 for(auto c:ui.battery_children)ShowWindow(c,ui.expanded?SW_SHOW:SW_HIDE);
 enable_controls();InvalidateRect(ui.battery_button,nullptr,FALSE);
 SetWindowPos(h,nullptr,0,0,px(settings::layout::width),px(settings::layout::panel_height(ui.expanded)),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
 SendMessageW(GetParent(h),layout_changed_message,0,0);
 if(ui.expanded){ui.refresh.request(ui.active);maybe_read();}else ui.refresh.cancel();
}
void make_ui(HWND h){
 for(unsigned i:{0u,2u,1u,3u,4u}){const bool sw=is_switch(i);const int y=i==0?4:i==2?56:i==1?settings::layout::battery_limit_y:i==3?settings::layout::overdrive_y:settings::layout::post_y;
  control(h,L"STATIC",names[i],0,16,y,410,20);auto& row=ui.rows[i];
  if(sw)row.selection=control(h,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,456,y-5,48,30,SELECT+static_cast<int>(i));
  else{row.selection=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,16,y+21,488,152,SELECT+static_cast<int>(i));for(int j=0;j<(i==0?3:4);++j)SendMessageW(row.selection,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(choice_name(i,j)));}
  ShowWindow(row.selection,SW_HIDE);
 }
 for(int y:{107,142,177,212,247,282})control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,y,488,1);
 control(h,L"STATIC",L"Intervalo de consulta Cooling",0,16,settings::layout::cooling_interval_y+3,300,22);
 ui.interval=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,344,settings::layout::cooling_interval_y-2,160,90,COOLING_INTERVAL);
 for(auto s:{L"1 segundo",L"2 segundos"})SendMessageW(ui.interval,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
 SendMessageW(ui.interval,CB_SETCURSEL,ui.interval_index,0);
 ui.battery_button=control(h,L"BUTTON",L"Batería (expandir)",BS_OWNERDRAW|WS_TABSTOP,16,settings::layout::battery_header_y,488,settings::layout::battery_header_height,BATTERY_EXPAND);
 ui.battery_children.push_back(control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,settings::layout::battery_header_y+34,488,1));
 for(unsigned i=0;i<battery_names.size();++i){const int y=settings::layout::telemetry_top+static_cast<int>(i)*settings::layout::telemetry_step;
  ui.battery_children.push_back(control(h,L"STATIC",battery_names[i],0,16,y,220,20));
  ui.values[i]=control(h,L"STATIC",L"—",SS_RIGHT|SS_ENDELLIPSIS,240,y,264,20);ui.battery_children.push_back(ui.values[i]);
 }
 for(auto c:ui.battery_children)ShowWindow(c,SW_HIDE);ui.ready=true;enable_controls();}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){try{switch(msg){case WM_CREATE:make_ui(h);return 0;case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);case WM_COMMAND:{if(LOWORD(w)==COOLING_INTERVAL&&reinterpret_cast<HWND>(l)==ui.interval){if(ui.ready&&!ui.closing&&ui.active&&(HIWORD(w)==CBN_SELENDOK||(HIWORD(w)==CBN_SELCHANGE&&!SendMessageW(ui.interval,CB_GETDROPPEDSTATE,0,0)))){int i=static_cast<int>(SendMessageW(ui.interval,CB_GETCURSEL,0,0));if(i==0||i==1)ui.interval_index=i;}return 0;}if(LOWORD(w)==timer_switch_id)return SendMessageW(GetParent(h),msg,w,l);if(LOWORD(w)==BATTERY_EXPAND&&HIWORD(w)==BN_CLICKED&&ui.ready&&!ui.closing&&ui.active&&reinterpret_cast<HWND>(l)==ui.battery_button){toggle_battery(h);return 0;}if(!ui.ready||ui.closing||ui.busy()||!ui.available||!ui.active)return 0;const int id=LOWORD(w),code=HIWORD(w);auto source=reinterpret_cast<HWND>(l);if(id>=SELECT&&id<SELECT+static_cast<int>(settings::count)&&source==ui.rows[id-SELECT].selection&&IsWindowEnabled(source)){const unsigned i=id-SELECT;if(is_switch(i)&&code==BN_CLICKED){const auto v=ui.shown.state[i].value;if(v)start(i,1-*v);}else if(!is_switch(i)){if(code==CBN_SELENDOK||(code==CBN_SELCHANGE&&!SendMessageW(source,CB_GETDROPPEDSTATE,0,0)))start(i,selected(i));else if(code==CBN_SELENDCANCEL)populate(i);}return 0;}break;}case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);if(d.CtlType==ODT_COMBOBOX){dark_ui::draw_combo_item(d);return TRUE;}if(d.CtlID==BATTERY_EXPAND){draw_battery_header(d);return TRUE;}if(d.CtlID==timer_switch_id)return SendMessageW(GetParent(h),msg,w,l);if(d.CtlID>=SELECT&&d.CtlID<SELECT+settings::count&&is_switch(d.CtlID-SELECT)){draw_switch(d);return TRUE;}break;}case WM_DESTROY:ui.ready=false;ui.closing=true;return 0;}}
 catch(...){if(msg==WM_CREATE)return -1;populate(-1);enable_controls();return 0;}return DefWindowProcW(h,msg,w,l);}
void maybe_read(){
 if(ui.available&&!ui.closing&&!ui.initial_started&&!ui.busy()){
  try{start(INITIAL_READ);ui.initial_started=true;}catch(...){enable_controls();}return;
 }
 if(ui.refresh.take(ui.active&&ui.expanded,ui.available,ui.busy(),ui.closing)){
  try{start(BATTERY_READ);}catch(...){enable_controls();}
 }
}
}
HWND create(HWND parent,HFONT font,int dpi){ui.font=font;ui.dpi=dpi;WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=dark_ui::brush();wc.lpszClassName=L"PredatorSettings.HardwarePanel";if(!RegisterClassW(&wc))throw std::runtime_error("Cannot register hardware panel");ui.panel=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"",WS_CHILD|WS_CLIPCHILDREN,0,px(settings::layout::panel_top),px(settings::layout::width),px(settings::layout::panel_height(false)),parent,nullptr,wc.hInstance,nullptr);if(!ui.panel)throw std::runtime_error("Cannot create hardware panel");return ui.panel;}
void show(bool active){if(!active)ui.refresh.cancel();else if(!ui.active&&ui.expanded)ui.refresh.request(true);ui.active=active;ShowWindow(ui.panel,active?SW_SHOW:SW_HIDE);enable_controls();maybe_read();}
void set_available(bool available){if(!ui.panel)return;ui.available=available;enable_controls();maybe_read();}
void refresh_battery(){if(!ui.panel||ui.closing||!ui.active||!ui.expanded)return;ui.refresh.request(true);maybe_read();}
bool battery_expanded() noexcept{return ui.expanded;}
unsigned cooling_interval_ms() noexcept{return settings::cooling_interval_ms(ui.interval_index);}
bool busy() noexcept{return ui.busy();}
HANDLE worker_handle() noexcept{return ui.busy()?ui.worker.native_handle():nullptr;}
void finish(){if(ui.busy())finish_impl();}
void begin_close(){ui.closing=true;ui.refresh.cancel();if(ui.panel)enable_controls();}
void cancel_close(){ui.closing=false;if(ui.panel){enable_controls();if(ui.active&&ui.expanded)ui.refresh.request(true);}}
void join(){if(ui.worker.joinable())ui.worker.join();}
}
