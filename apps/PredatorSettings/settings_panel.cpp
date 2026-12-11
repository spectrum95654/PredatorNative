#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <atomic>
#include <algorithm>
#include <cwchar>
#include <optional>
#include <string>
#include <thread>
#include <stdexcept>
#include <utility>
#include <vector>
#include "settings_model.hpp"
#include "cpu_power.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#include "ui_status.hpp"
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
constexpr int SELECT=100, BATTERY_EXPAND=150,CPU_EXPAND=151,CPU_SOURCE=152,CPU_VALUE=153,CPU_APPLY=157,CPU_CLASS=158,CAL_START=160,CAL_CANCEL=161,CAL_YES=162,CAL_NO=163,CREDITS_EXPAND=168,PREFS_EXPAND=169;
constexpr int INITIAL_READ=-1, BATTERY_READ=-2, CPU_READ=-3, CPU_WRITE=-4, CAL_WRITE=-5, DISPLAY_READ=-6;
constexpr UINT_PTR CAL_REFRESH=190;
constexpr std::array<const wchar_t*,settings::layout::telemetry_count> battery_names{L"Nivel de carga",L"Salud de la batería",L"Desgaste",L"Ciclos de carga",L"Temperatura de la batería",L"Capacidad de diseño",L"Capacidad máxima actual",L"Energía restante",L"Tensión",L"Corriente",L"Potencia de carga o descarga",L"Estado de alimentación",L"Fabricante",L"Calibración de batería"};
constexpr std::array<const wchar_t*,settings::count> names{L"Modo gráfico (MUX)",L"Límite de carga al 80 %",L"Carga USB con el equipo apagado",L"Overdrive de pantalla",L"Animación de arranque (POST)",L"Bloquear tecla Windows"};
constexpr const wchar_t* mux_choices[]={L"Optimus",L"Solo NVIDIA",L"Automático"};
constexpr const wchar_t* battery_choices[]={L"100 %",L"80 %"};
constexpr const wchar_t* usb_choices[]={L"Desactivada",L"Hasta 10 % de batería",L"Hasta 20 % de batería",L"Hasta 30 % de batería"};
constexpr const wchar_t* display_choices[]={L"Desactivado",L"Activado"};
struct State {std::optional<int> value;bool writable=false;};
struct Result {std::array<State,settings::count> state{};std::array<std::wstring,settings::layout::telemetry_count> telemetry{};CalibrationStatus calibration=CalibrationStatus::Unknown;bool initial_complete=false,cal_failed=false;};
struct Row {HWND selection{};};
struct Ui {
 std::array<Row,settings::count> rows{};HWND battery_button{};std::array<HWND,settings::layout::telemetry_count> values{};std::vector<HWND> battery_children;HFONT font{},heading{};int dpi=96;HWND panel{};
 std::thread worker;Result result{},shown{};int task=-1;bool ready=false,closing=false,available=false,active=false,initial_started=false,expanded=false;
 settings::BatteryRefresh refresh;bool display_pending=false;std::atomic<bool> read_initial{false};bool battery_created=false;
 HWND cal_label{},cal_start{},cal_cancel{};bool cal_timer=false;
 bool prefs_open=false,credits_open=false;HWND prefs_header{},credits_header{},credits_text{},reset_note{};std::array<HWND,2> prefs_buttons{};int cal_confirm=0;HWND cal_note{},cal_yes{},cal_no{};
 bool cpu_open=false,cpu_pending=false,cpu_created=false,cpu_failed=false;HWND cpu_header{},cpu_source{},cpu_class{},cpu_apply{};std::array<HWND,4> cpu_values{};std::array<HWND,3> cpu_spins{};std::vector<HWND> cpu_children;std::vector<POINT> cpu_positions;cpu_power::State cpu_state{},cpu_result{};
 bool busy()const noexcept{return worker.joinable();}
} ui;

int px(int n){return MulDiv(n,ui.dpi,96);}

const wchar_t* choice_name(unsigned i,int v){if(!settings::valid(static_cast<Field>(i),v))return L"Sin verificar";switch(static_cast<Field>(i)){case Field::Mux:return mux_choices[v];case Field::Battery:return battery_choices[v];case Field::Usb:return usb_choices[v];case Field::Overdrive:case Field::PostAnimation:case Field::WindowsLock:return display_choices[v];}return L"Sin verificar";}
State read_one(Field f){State s;try{switch(f){
 case Field::Mux:{const auto m=read_mux();s.value=settings::mux_index(m.configured);s.writable=m.capabilities==7;break;}
 case Field::Battery:s.value=read_battery_limit().limited()?1:0;s.writable=true;break;
 case Field::Usb:s.value=settings::usb_index(read_usb_charge());s.writable=true;break;
 case Field::Overdrive:s.value=read_overdrive()?1:0;s.writable=true;break;
 case Field::PostAnimation:s.value=read_post_animation()?1:0;s.writable=true;break;case Field::WindowsLock:s.value=read_windows_lock()?1:0;s.writable=true;break;
 }}catch(...){s.value.reset();s.writable=false;}return s;}
void write_one(Field f,int v){if(!settings::valid(f,v))throw std::invalid_argument("Invalid setting");switch(f){case Field::Mux:set_mux(settings::mux_mode(v));break;case Field::Battery:set_battery_limit(v==1);break;case Field::Usb:set_usb_charge(settings::usb_mode(v));break;case Field::Overdrive:set_overdrive(v==1);break;case Field::PostAnimation:set_post_animation(v==1);break;case Field::WindowsLock:set_windows_lock(v==1);break;}}
std::wstring format_value(double value,const wchar_t* format){wchar_t text[80]{};swprintf_s(text,80,format,value);return text;}
const wchar_t* calibration_text(CalibrationStatus s){switch(s){case CalibrationStatus::Unsupported:return L"No compatible";case CalibrationStatus::Inactive:return L"Disponible / inactiva";case CalibrationStatus::Active:return L"En curso";default:return L"Sin verificar";}}
void read_telemetry(Result& r){
 auto& t=r.telemetry;t.fill(L"—");BatteryHealth health{};BatteryTelemetry b{};
 r.calibration=CalibrationStatus::Unknown;
 try{const auto limit=read_battery_limit();r.calibration=battery_calibration_status(limit);r.state[static_cast<unsigned>(Field::Battery)]={limit.limited()?1:0,true};}catch(...){r.state[static_cast<unsigned>(Field::Battery)]={};}
 t[settings::layout::calibration_index]=calibration_text(r.calibration);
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
void display_unknown(Result& r){r.state[static_cast<unsigned>(Field::Overdrive)]={};r.state[static_cast<unsigned>(Field::WindowsLock)]={};}
void decode_display(Result& r,uint64_t raw){display_unknown(r);try{r.state[static_cast<unsigned>(Field::Overdrive)]={decode_overdrive(raw)?1:0,true};}catch(...){}try{r.state[static_cast<unsigned>(Field::WindowsLock)]={decode_windows_lock(raw)?1:0,true};}catch(...){}}
void read_display(Result& r){display_unknown(r);try{decode_display(r,read_display_profile_raw());}catch(...){}}
void run_work(int index,int requested,Result previous){
 Result r=std::move(previous);
 try{if(index==INITIAL_READ&&!ui.read_initial.load(std::memory_order_acquire)){r.initial_complete=false;ui.result=std::move(r);return;}ComSession com;OperationLock lock;if(index==INITIAL_READ){
  r.initial_complete=false;
  for(unsigned i=0;i<settings::count;++i){if(!ui.read_initial.load(std::memory_order_acquire)){ui.result=std::move(r);return;}if(i==static_cast<unsigned>(Field::WindowsLock))continue;
   if(i==static_cast<unsigned>(Field::Overdrive)){read_display(r); }
   else r.state[i]=read_one(static_cast<Field>(i));}
  r.initial_complete=true;
 }else if(index==DISPLAY_READ){if(ui.read_initial.load(std::memory_order_acquire))read_display(r);
 }else if(index==static_cast<int>(Field::WindowsLock)){try{decode_display(r,set_windows_lock(requested!=0));}catch(...){read_display(r);}
 }else if(index==CAL_WRITE){
  r.cal_failed=false;try{set_battery_calibration(requested!=0);}catch(...){r.cal_failed=true;}read_telemetry(r);
 }else if(index==BATTERY_READ){
  read_telemetry(r);
 }else{
  const auto f=static_cast<Field>(index);const auto i=static_cast<unsigned>(index);
  auto before=read_one(f);r.state[i]=before;
  if(before.value&&before.writable&&*before.value!=requested){
   try{write_one(f,requested);}catch(...){}
   r.state[i]=read_one(f);
  }
 }}catch(...){if(index==INITIAL_READ){for(auto& s:r.state)s=State{};r.telemetry.fill(L"—");r.initial_complete=true;}else if(index==DISPLAY_READ||index==static_cast<int>(Field::WindowsLock)){display_unknown(r);}else if(index==BATTERY_READ||index==CAL_WRITE){r.cal_failed=index==CAL_WRITE;r.telemetry.fill(L"—");r.calibration=CalibrationStatus::Unknown;r.telemetry[settings::layout::calibration_index]=calibration_text(r.calibration);}else r.state[static_cast<unsigned>(index)]=State{};}
 ui.result=std::move(r);
}
HWND control(HWND h,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0,DWORD ex=0){auto c=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(height),h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!c)throw std::runtime_error("CreateWindowExW failed");SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(ui.font),TRUE);dark_ui::attach(c,cls,style);return c;}
int selected(unsigned i){return static_cast<int>(SendMessageW(ui.rows[i].selection,CB_GETCURSEL,0,0));}
bool is_switch(unsigned i){return i==1||i==3||i==4||i==5;}
void maybe_read();
void cpu_enable();
void calibration_controls(){
 if(!ui.battery_created)return;
 const auto state=ui.shown.calibration;
 const bool ready=ui.active&&ui.expanded&&!ui.closing&&!ui.busy()&&ui.available;
 SetWindowTextW(ui.cal_label,state==CalibrationStatus::Active?L"Mantén el cargador conectado y evita la suspensión.":L"Requiere CA, carga ≥ 50 % y límite del 80 % desactivado.");
 EnableWindow(ui.cal_start,ready&&state==CalibrationStatus::Inactive);
 EnableWindow(ui.cal_cancel,ready&&state==CalibrationStatus::Active);
 
 for(auto c:{ui.cal_note,ui.cal_yes,ui.cal_no})if(c)ShowWindow(c,ui.expanded&&ui.cal_confirm?SW_SHOW:SW_HIDE);if(ui.cal_yes)EnableWindow(ui.cal_yes,ready&&ui.cal_confirm);if(ui.cal_no)EnableWindow(ui.cal_no,ui.cal_confirm!=0);
 const bool poll=ui.active&&ui.expanded&&!ui.closing&&state==CalibrationStatus::Active;
 if(poll&&!ui.cal_timer)ui.cal_timer=SetTimer(ui.panel,CAL_REFRESH,60000,nullptr)!=0;
 if(!poll&&ui.cal_timer){KillTimer(ui.panel,CAL_REFRESH);ui.cal_timer=false;}
}
void enable_controls(){
 const bool blocked=ui.busy()||ui.closing||!ui.available||!ui.active;
 for(unsigned i=0;i<settings::count;++i){auto& row=ui.rows[i];const auto& state=ui.shown.state[i];const bool known=state.value.has_value();
  ShowWindow(row.selection,known?SW_SHOW:SW_HIDE);EnableWindow(row.selection,known&&!blocked&&state.writable&&(i!=static_cast<unsigned>(Field::Battery)||ui.shown.calibration!=CalibrationStatus::Active));
 }
 cpu_enable();calibration_controls();for(auto c:ui.prefs_buttons)if(c)EnableWindow(c,!blocked);
}
void populate(int index){for(unsigned i=0;i<settings::count;++i){if(index>=0&&static_cast<unsigned>(index)!=i)continue;const auto& state=ui.shown.state[i];auto c=ui.rows[i].selection;if(is_switch(i)){SetWindowTextW(c,state.value?choice_name(i,*state.value):L"");InvalidateRect(c,nullptr,TRUE);}else SendMessageW(c,CB_SETCURSEL,state.value?*state.value:-1,0);}for(unsigned i=0;i<ui.values.size();++i)if(ui.values[i])SetWindowTextW(ui.values[i],ui.shown.telemetry[i].empty()?L"—":ui.shown.telemetry[i].c_str());}
void draw_switch(const DRAWITEMSTRUCT& d){
 const auto v=ui.shown.state[d.CtlID-SELECT].value;
 dark_ui::toggle(d,v.value_or(0)!=0,v.has_value());
}

void start(int index,int requested=0){if(ui.busy()||ui.closing||!ui.available||(index>=0&&!ui.active)||((index==BATTERY_READ||index==CAL_WRITE)&&(!ui.active||!ui.expanded)))return;if(index>=0){if(index>=static_cast<int>(settings::count))return;const auto& s=ui.shown.state[static_cast<unsigned>(index)];if(!settings::can_apply(static_cast<Field>(index),s.value,requested,false,s.writable))return;}ui.task=index;try{ui.worker=std::thread(run_work,index,requested,ui.shown);}catch(...){ui.task=-1;throw;}if(index>=0)populate(index);enable_controls();SendMessageW(GetParent(ui.panel),work_started_message,0,0);}
void cpu_populate();
void finish_impl(){ui.worker.join();const int index=ui.task;ui.task=-1;
 if(index==CPU_READ||index==CPU_WRITE){if(!ui.cpu_pending)ui.cpu_state=ui.cpu_result;if(!ui.closing&&ui.active&&ui.cpu_open&&!ui.cpu_pending){cpu_populate();if(ui.cpu_failed)ui_status::show(ui.panel,L"No se pudo confirmar el ajuste. Comprueba los límites mínimo y máximo y el plan activo.");}}
 else{ui.shown=std::move(ui.result);if(index==INITIAL_READ&&!ui.shown.initial_complete)ui.initial_started=false;if(!ui.closing){populate(index==static_cast<int>(Field::WindowsLock)?DISPLAY_READ:index);if(index==CAL_WRITE&&ui.shown.cal_failed)ui_status::show(ui.panel,L"No se pudo confirmar la operación de calibración. Comprueba el estado real antes de volver a intentarlo.");}}
 if(!ui.closing)enable_controls();
}
int extra_height(){return settings::layout::system_extra(ui.cpu_open,ui.prefs_open,ui.credits_open,ui.expanded&&ui.cal_confirm);}
bool cpu_class1(){return SendMessageW(ui.cpu_class,CB_GETCURSEL,0,0)==1;}
void cpu_enable(){if(!ui.cpu_created)return;const bool enabled=ui.active&&ui.cpu_open&&!ui.busy()&&ui.available&&!ui.closing;
 EnableWindow(ui.cpu_source,enabled);EnableWindow(ui.cpu_class,enabled);
 for(unsigned i=0;i<4;++i){const bool available=enabled&&!ui.cpu_pending&&ui.cpu_state.values[i].has_value();EnableWindow(ui.cpu_values[i],available);if(i<3)EnableWindow(ui.cpu_spins[i],available);}
 EnableWindow(ui.cpu_apply,enabled&&!ui.cpu_pending&&ui.cpu_state.valid&&ui.cpu_state.values[0]&&ui.cpu_state.values[1]);}
void cpu_populate(){for(unsigned i=0;i<4;++i){auto v=ui.cpu_state.values[i];if(i<3){if(v)SendMessageW(ui.cpu_spins[i],UDM_SETPOS32,0,static_cast<LPARAM>(*v));SetWindowTextW(ui.cpu_values[i],v?std::to_wstring(*v).c_str():L"");}else SendMessageW(ui.cpu_values[i],CB_SETCURSEL,v?static_cast<WPARAM>(*v):static_cast<WPARAM>(-1),0);}cpu_enable();}
void cpu_start(std::optional<cpu_power::Values> desired={}){
 if(ui.busy()||!ui.available||ui.closing||!ui.active||!ui.cpu_open)return;
 const bool ac=SendMessageW(ui.cpu_source,CB_GETCURSEL,0,0)==0,cls=cpu_class1();
 const auto before=ui.cpu_state;ui.cpu_pending=false;ui.cpu_failed=false;ui.task=desired?CPU_WRITE:CPU_READ;
 try{ui.worker=std::thread([ac,cls,before,desired]{cpu_power::State state{};bool failed=false;try{if(desired)failed=!cpu_power::write(ac,cls,before,*desired);state=cpu_power::read(ac,cls);}catch(...){failed=desired.has_value();}ui.cpu_result=state;ui.cpu_failed=failed;});}
 catch(...){ui.task=-1;ui.cpu_pending=!desired;throw;}
 enable_controls();SendMessageW(GetParent(ui.panel),work_started_message,0,0);
}
void cpu_read(){ui.cpu_pending=true;ui.cpu_state={};cpu_populate();maybe_read();}
void layout_cpu(HWND h){int base=settings::layout::cpu_header_top(ui.expanded)+(ui.expanded&&ui.cal_confirm?settings::layout::calibration_confirm_height:0);SetWindowPos(ui.cpu_header,nullptr,px(16),px(base),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);SetWindowTextW(ui.cpu_header,ui.cpu_open?L"Procesador (Windows) ▴":L"Procesador (Windows) ▾");for(size_t i=0;i<ui.cpu_children.size();++i){auto pt=ui.cpu_positions[i];SetWindowPos(ui.cpu_children[i],nullptr,pt.x,pt.y+px(base),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);ShowWindow(ui.cpu_children[i],ui.cpu_open?SW_SHOW:SW_HIDE);}const int pref=settings::layout::prefs_top(ui.expanded,ui.cpu_open)+(ui.expanded&&ui.cal_confirm?settings::layout::calibration_confirm_height:0);
 auto place=[&](HWND c,int x,int y){SetWindowPos(c,nullptr,px(x),px(y),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);};
 place(ui.prefs_header,16,pref);SetWindowTextW(ui.prefs_header,ui.prefs_open?L"Restaurar valores predeterminados ▴":L"Restaurar valores predeterminados ▾");
 place(ui.reset_note,16,pref+settings::layout::reset_note_offset);ShowWindow(ui.reset_note,ui.prefs_open?SW_SHOW:SW_HIDE);
 for(unsigned i=0;i<2;++i){place(ui.prefs_buttons[i],16+250*static_cast<int>(i),pref+settings::layout::reset_buttons_offset);ShowWindow(ui.prefs_buttons[i],ui.prefs_open?SW_SHOW:SW_HIDE);}
 const int credits=pref+settings::layout::prefs_body_end(ui.prefs_open)+settings::layout::section_gap;place(ui.credits_header,16,credits);SetWindowTextW(ui.credits_header,ui.credits_open?L"Créditos ▴":L"Créditos ▾");place(ui.credits_text,16,credits+34);ShowWindow(ui.credits_text,ui.credits_open?SW_SHOW:SW_HIDE);
 SetWindowPos(h,nullptr,0,0,px(settings::layout::width),px(settings::layout::panel_height(ui.expanded)+extra_height()),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);SendMessageW(GetParent(h),layout_changed_message,0,0);RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);}
void cpu_apply(HWND h){if(ui.busy()||!ui.available||ui.cpu_pending||!ui.cpu_state.valid)return;auto requested=ui.cpu_state.values;
 for(unsigned i=0;i<4;++i)if(requested[i]){
  if(i<3){wchar_t text[16]{};GetWindowTextW(ui.cpu_values[i],text,16);const auto v=cpu_power_model::percent_text(text);if(!v){ui_status::show(h,L"Introduce un número entero entre 0 y 100.");SetFocus(ui.cpu_values[i]);return;}requested[i]=static_cast<DWORD>(*v);}
  else{auto v=SendMessageW(ui.cpu_values[i],CB_GETCURSEL,0,0);if(v<0||v>6)return;requested[i]=static_cast<DWORD>(v);}}
 if(!cpu_power_model::valid(ui.cpu_state.values,requested)){ui_status::show(h,L"El mínimo no puede superar el máximo. El máximo debe ser mayor que cero.");return;}
 cpu_start(requested);
}
void make_battery(HWND h);
void toggle_battery(HWND h){
 if(!ui.expanded)make_battery(h);
 ui.cal_confirm=0;ui.expanded=!ui.expanded;if(ui.expanded){ui.cpu_open=false;ui.cpu_pending=false;ui.prefs_open=false;ui.credits_open=false;}
 SetWindowTextW(ui.battery_button,ui.expanded?L"Batería ▴":L"Batería ▾");
 for(auto c:ui.battery_children)ShowWindow(c,ui.expanded?SW_SHOW:SW_HIDE);
 enable_controls();InvalidateRect(ui.battery_button,nullptr,FALSE);
 layout_cpu(h);
 if(ui.expanded){ui.shown.calibration=CalibrationStatus::Unknown;ui.shown.telemetry[settings::layout::calibration_index]=calibration_text(ui.shown.calibration);populate(BATTERY_READ);calibration_controls();ui.refresh.request(ui.active);maybe_read();}else ui.refresh.cancel();
}
void make_battery(HWND h){if(ui.battery_created)return;
 try{ui.battery_children.reserve(5+2*settings::layout::telemetry_count);
 ui.battery_children.push_back(control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,settings::layout::battery_header_y+34,488,1));
 for(unsigned i=0;i<battery_names.size();++i){const int y=settings::layout::telemetry_top+static_cast<int>(i)*settings::layout::telemetry_step;
  ui.battery_children.push_back(control(h,L"STATIC",battery_names[i],0,16,y,220,20));
  ui.values[i]=control(h,L"STATIC",L"—",SS_RIGHT|SS_ENDELLIPSIS,240,y,264,20);ui.battery_children.push_back(ui.values[i]);
 }
 auto cal_control=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0){auto c=control(h,cls,text,style,x,y,w,height,id);ui.battery_children.push_back(c);return c;};
 ui.cal_label=cal_control(L"STATIC",L"Requiere CA, carga ≥ 50 % y límite del 80 % desactivado.",0,16,settings::layout::calibration_note_y,488,20);
 ui.cal_start=cal_control(L"BUTTON",L"Calibrar batería…",WS_TABSTOP,16,settings::layout::calibration_buttons_y,238,28,CAL_START);
 ui.cal_cancel=cal_control(L"BUTTON",L"Cancelar calibración…",WS_TABSTOP,266,settings::layout::calibration_buttons_y,238,28,CAL_CANCEL);
 ui.cal_note=cal_control(L"STATIC",L"",SS_LEFT|SS_NOPREFIX,16,settings::layout::calibration_buttons_y+32,488,40);
 ui.cal_yes=cal_control(L"BUTTON",L"Confirmar",WS_TABSTOP,16,settings::layout::calibration_buttons_y+76,238,28,CAL_YES);
 ui.cal_no=cal_control(L"BUTTON",L"Cancelar",WS_TABSTOP,266,settings::layout::calibration_buttons_y+76,238,28,CAL_NO);
 for(auto c:ui.battery_children)ShowWindow(c,SW_HIDE);
 ui.battery_created=true;}
 catch(...){for(auto c:ui.battery_children)DestroyWindow(c);ui.battery_children.clear();ui.values.fill(nullptr);ui.cal_label=ui.cal_start=ui.cal_cancel=nullptr;throw;}
}
void make_cpu(HWND h){if(ui.cpu_created)return;
 try{ui.cpu_children.reserve(18);ui.cpu_positions.reserve(18);
 auto child=[&](const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int ht,int id=0){auto c=control(h,cls,txt,style,x,y,w,ht,id);ShowWindow(c,SW_HIDE);ui.cpu_children.push_back(c);ui.cpu_positions.push_back({px(x),px(y)});return c;};
 child(L"STATIC",L"Alimentación",0,16,settings::layout::cpu_selector_y-20,236,18);child(L"STATIC",L"Tipo de núcleos",0,268,settings::layout::cpu_selector_y-20,236,18);
 ui.cpu_source=child(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,16,settings::layout::cpu_selector_y,236,100,CPU_SOURCE);for(auto n:{L"Con adaptador CA",L"Con batería"})SendMessageW(ui.cpu_source,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));SendMessageW(ui.cpu_source,CB_SETCURSEL,0,0);
 ui.cpu_class=child(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,268,settings::layout::cpu_selector_y,236,100,CPU_CLASS);for(auto n:{L"Eficiencia (clase 0)",L"Rendimiento (clase 1)"})SendMessageW(ui.cpu_class,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));SendMessageW(ui.cpu_class,CB_SETCURSEL,0,0);
 child(L"STATIC",L"EPP: 0 = rendimiento · 100 = ahorro.",0,16,settings::layout::cpu_note_y,488,20);
 child(L"STATIC",L"El modo de refuerzo es común a ambos tipos de núcleos.",0,16,settings::layout::cpu_note_y+20,488,20);
 const wchar_t* cpu_names[]={L"Estado mínimo (%)",L"Estado máximo (%)",L"Preferencia energética EPP (%)",L"Modo de refuerzo"};const wchar_t* boost[]={L"Deshabilitado",L"Habilitado",L"Agresivo",L"Eficiente habilitado",L"Eficiente agresivo",L"Agresivo a frecuencia garantizada",L"Eficiente agresivo a frecuencia garantizada"};
 for(int i=0;i<4;++i){int y=settings::layout::cpu_field_y+i*settings::layout::cpu_field_step;child(L"STATIC",cpu_names[i],0,16,y+4,226,22);
 if(i<3){auto c=ui.cpu_values[i]=child(L"EDIT",L"",ES_NUMBER|ES_CENTER|WS_TABSTOP|ES_AUTOHSCROLL,410,y,70,30,CPU_VALUE+i);SendMessageW(c,EM_SETLIMITTEXT,3,0);
  auto spin=ui.cpu_spins[i]=child(UPDOWN_CLASSW,L"",UDS_SETBUDDYINT|UDS_ARROWKEYS|UDS_NOTHOUSANDS,482,y,22,30);SendMessageW(spin,UDM_SETBUDDY,reinterpret_cast<WPARAM>(c),0);SendMessageW(spin,UDM_SETRANGE32,0,100);}
 else{auto c=ui.cpu_values[i]=child(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,250,y,254,210,CPU_VALUE+i);for(auto txt:boost)SendMessageW(c,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(txt));}}
 ui.cpu_apply=child(L"BUTTON",L"Aplicar",WS_TABSTOP,394,settings::layout::cpu_apply_y,110,settings::layout::cpu_apply_height,CPU_APPLY);ui.cpu_created=true;}catch(...){for(auto c:ui.cpu_children)DestroyWindow(c);ui.cpu_children.clear();ui.cpu_positions.clear();ui.cpu_values.fill(nullptr);ui.cpu_spins.fill(nullptr);ui.cpu_source=ui.cpu_class=ui.cpu_apply=nullptr;throw;}}
void make_ui(HWND h){
 for(unsigned i:{0u,2u,1u,3u,4u,5u}){const bool sw=is_switch(i);const int y=i==0?settings::layout::mux_y:i==2?settings::layout::usb_y:i==1?settings::layout::battery_limit_y:i==3?settings::layout::overdrive_y:i==4?settings::layout::post_y:settings::layout::windows_lock_y;
  control(h,L"STATIC",names[i],0,16,y,410,20);auto& row=ui.rows[i];
  if(sw)row.selection=control(h,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,456,y-5,48,30,SELECT+static_cast<int>(i));
  else{row.selection=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,16,y+settings::layout::combo_offset,488,152,SELECT+static_cast<int>(i));for(int j=0;j<(i==0?3:4);++j)SendMessageW(row.selection,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(choice_name(i,j)));}
  ShowWindow(row.selection,SW_HIDE);
 }
 for(int y:{settings::layout::battery_limit_y-10,settings::layout::overdrive_y-9,settings::layout::timer_y-9,settings::layout::post_y-9,settings::layout::windows_lock_y-9,settings::layout::battery_header_y-10})control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,y,488,1);
 ui.battery_button=control(h,L"BUTTON",L"Batería ▾",WS_TABSTOP,16,settings::layout::battery_header_y,488,settings::layout::battery_header_height,BATTERY_EXPAND);
 ui.cpu_header=control(h,L"BUTTON",L"Procesador (Windows) ▾",WS_TABSTOP,16,0,488,30,CPU_EXPAND);
ui.prefs_header=control(h,L"BUTTON",L"Restaurar valores predeterminados ▾",WS_TABSTOP,16,0,488,30,PREFS_EXPAND);
 ui.reset_note=control(h,L"STATIC",L"Restablece iluminación y teclas especiales. Conserva el perfil, los ventiladores y el plan de energía.",SS_LEFT|SS_NOPREFIX,16,0,488,settings::layout::reset_note_height);
 ui.prefs_buttons[0]=control(h,L"BUTTON",L"Restaurar",WS_TABSTOP,16,0,238,30,prefs_first_id);
 ui.prefs_buttons[1]=control(h,L"BUTTON",L"Cancelar",WS_TABSTOP,266,0,238,30,prefs_first_id+1);
 ui.credits_header=control(h,L"BUTTON",L"Créditos ▾",WS_TABSTOP,16,0,488,30,CREDITS_EXPAND);
 ui.credits_text=control(h,L"STATIC",L"Abel Elias Ledo Amachi · Autor y desarrollador\nPredatorNative · C++17 / Win32 · AMD64\nProyecto independiente de Acer",SS_LEFT|SS_NOPREFIX,16,0,488,64);
 for(auto header:{ui.battery_button,ui.cpu_header,ui.prefs_header,ui.credits_header})SendMessageW(header,WM_SETFONT,reinterpret_cast<WPARAM>(ui.heading),TRUE);ui.ready=true;layout_cpu(h);enable_controls();}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){try{switch(msg){case WM_CREATE:make_ui(h);return 0;case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);case WM_COMMAND:{if(ui.ready&&!ui.closing&&ui.active){int id=LOWORD(w);if(id==CPU_EXPAND&&HIWORD(w)==BN_CLICKED){if(!ui.cpu_open)make_cpu(h);ui.cpu_open=!ui.cpu_open;if(ui.cpu_open){ui.prefs_open=false;ui.credits_open=false;ui.cal_confirm=0;if(ui.expanded){ui.expanded=false;SetWindowTextW(ui.battery_button,L"Batería ▾");ui.refresh.cancel();for(auto c:ui.battery_children)ShowWindow(c,SW_HIDE);InvalidateRect(ui.battery_button,nullptr,FALSE);}cpu_read();}else ui.cpu_pending=false;layout_cpu(h);enable_controls();return 0;}if((id==CPU_SOURCE||id==CPU_CLASS)&&HIWORD(w)==CBN_SELCHANGE&&ui.cpu_open){cpu_read();return 0;}if(id==CPU_APPLY&&HIWORD(w)==BN_CLICKED&&ui.cpu_open){cpu_apply(h);return 0;}if(id==PREFS_EXPAND&&HIWORD(w)==BN_CLICKED){ui.prefs_open=!ui.prefs_open;if(ui.prefs_open){ui.credits_open=false;ui.cal_confirm=0;ui.cpu_open=false;ui.cpu_pending=false;if(ui.expanded){ui.expanded=false;SetWindowTextW(ui.battery_button,L"Batería ▾");ui.refresh.cancel();for(auto c:ui.battery_children)ShowWindow(c,SW_HIDE);InvalidateRect(ui.battery_button,nullptr,FALSE);}}layout_cpu(h);enable_controls();return 0;}if(id==CREDITS_EXPAND&&HIWORD(w)==BN_CLICKED){ui.credits_open=!ui.credits_open;if(ui.credits_open){ui.prefs_open=false;ui.cpu_open=false;ui.cpu_pending=false;ui.cal_confirm=0;if(ui.expanded){ui.expanded=false;SetWindowTextW(ui.battery_button,L"Batería ▾");ui.refresh.cancel();for(auto c:ui.battery_children)ShowWindow(c,SW_HIDE);}}layout_cpu(h);enable_controls();return 0;}
 if(id==prefs_first_id+1&&HIWORD(w)==BN_CLICKED){ui.prefs_open=false;layout_cpu(h);return 0;}
 if(id==prefs_first_id&&HIWORD(w)==BN_CLICKED&&ui.prefs_open&&!ui.busy()&&ui.available){ui.prefs_open=false;layout_cpu(h);return SendMessageW(GetParent(h),msg,w,l);}}if(LOWORD(w)==timer_switch_id)return SendMessageW(GetParent(h),msg,w,l);if(LOWORD(w)==BATTERY_EXPAND&&HIWORD(w)==BN_CLICKED&&ui.ready&&!ui.closing&&ui.active&&reinterpret_cast<HWND>(l)==ui.battery_button){toggle_battery(h);return 0;}if(!ui.ready||ui.closing||ui.busy()||!ui.available||!ui.active)return 0;const int id=LOWORD(w),code=HIWORD(w);auto source=reinterpret_cast<HWND>(l);if(ui.expanded&&ui.battery_created&&code==BN_CLICKED&&source&&IsWindowEnabled(source)){
 if((id==CAL_START&&source==ui.cal_start&&ui.shown.calibration==CalibrationStatus::Inactive)||(id==CAL_CANCEL&&source==ui.cal_cancel&&ui.shown.calibration==CalibrationStatus::Active)){
  ui.cal_confirm=id==CAL_START?1:2;SetWindowTextW(ui.cal_note,ui.cal_confirm==1?L"Puede durar horas. Conecta el adaptador CA, carga ≥ 50 % y desactiva el límite del 80 %. Evita suspender o apagar.":L"¿Cancelar la calibración en curso?");calibration_controls();layout_cpu(h);return 0;}
 if(id==CAL_NO){ui.cal_confirm=0;calibration_controls();layout_cpu(h);return 0;}
 if(id==CAL_YES&&ui.cal_confirm){const int action=ui.cal_confirm;ui.cal_confirm=0;calibration_controls();layout_cpu(h);
  if(action==2){if(ui.shown.calibration==CalibrationStatus::Active)start(CAL_WRITE,0);else ui_status::show(h,L"La calibración ya no está activa");return 0;}
  if(ui.shown.calibration!=CalibrationStatus::Inactive)return 0;
  const auto& limit=ui.shown.state[static_cast<unsigned>(Field::Battery)].value;
  if(!limit||*limit!=0){ui_status::show(h,L"Desactiva el límite de carga al 80 %");return 0;}
  SYSTEM_POWER_STATUS power{};if(!GetSystemPowerStatus(&power)||power.ACLineStatus!=1||power.BatteryLifePercent<50||power.BatteryLifePercent>100){ui_status::show(h,L"Requiere CA y carga ≥ 50 %");return 0;}
  start(CAL_WRITE,1);return 0;}
 }if(id>=SELECT&&id<SELECT+static_cast<int>(settings::count)&&source==ui.rows[id-SELECT].selection&&IsWindowEnabled(source)){const unsigned i=id-SELECT;if(is_switch(i)&&code==BN_CLICKED){const auto v=ui.shown.state[i].value;if(v)start(i,1-*v);}else if(!is_switch(i)){if(code==CBN_SELENDOK||(code==CBN_SELCHANGE&&!SendMessageW(source,CB_GETDROPPEDSTATE,0,0)))start(i,selected(i));else if(code==CBN_SELENDCANCEL)populate(i);}return 0;}break;}case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);if(d.CtlType==ODT_COMBOBOX){dark_ui::draw_combo_item(d);return TRUE;}if(d.CtlID==timer_switch_id)return SendMessageW(GetParent(h),msg,w,l);if(d.CtlID>=SELECT&&d.CtlID<SELECT+settings::count&&is_switch(d.CtlID-SELECT)){draw_switch(d);return TRUE;}break;}case WM_TIMER:if(w==CAL_REFRESH){if(ui.active&&ui.expanded&&!ui.closing&&ui.shown.calibration==CalibrationStatus::Active){ui.refresh.request(true);maybe_read();}return 0;}break;case WM_DESTROY:KillTimer(h,CAL_REFRESH);ui.ready=false;ui.closing=true;return 0;}}
 catch(...){if(msg==WM_CREATE)return -1;populate(-1);enable_controls();return 0;}return DefWindowProcW(h,msg,w,l);}
void maybe_read(){
 if(ui.active&&ui.available&&!ui.closing&&!ui.initial_started&&!ui.busy()){
  try{start(INITIAL_READ);ui.initial_started=true;}catch(...){enable_controls();}return;
 }
 if(ui.display_pending&&ui.active&&ui.available&&!ui.busy()&&!ui.closing){ui.display_pending=false;try{start(DISPLAY_READ);}catch(...){enable_controls();}return;}
 if(ui.cpu_pending&&ui.cpu_open&&ui.active&&ui.available&&!ui.busy()&&!ui.closing){try{cpu_start();}catch(...){ui.cpu_pending=false;cpu_enable();}return;}
 if(ui.refresh.take(ui.active&&ui.expanded,ui.available,ui.busy(),ui.closing)){
  try{start(BATTERY_READ);}catch(...){enable_controls();}
 }
}
}
HWND create(HWND parent,HFONT font,HFONT heading,int dpi){ui.font=font;ui.heading=heading;ui.dpi=dpi;WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=dark_ui::brush();wc.lpszClassName=L"PredatorSettings.HardwarePanel";if(!RegisterClassW(&wc))throw std::runtime_error("Cannot register hardware panel");ui.panel=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"",WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS,0,px(settings::layout::panel_top),px(settings::layout::width),px(settings::layout::panel_height(false)+extra_height()),parent,nullptr,wc.hInstance,nullptr);if(!ui.panel)throw std::runtime_error("Cannot create hardware panel");return ui.panel;}
void show(bool active){if(!ui.panel)return;const bool entering=active&&!ui.active;ui.active=active;ui.read_initial.store(active,std::memory_order_release);if(!active){ui.refresh.cancel();ui.cpu_pending=false;ui.display_pending=false;}else if(entering){if(ui.initial_started&&ui.shown.initial_complete)ui.display_pending=true;if(ui.expanded)ui.refresh.request(true);}if(entering&&ui.cpu_open)cpu_read();ShowWindow(ui.panel,active?SW_SHOW:SW_HIDE);enable_controls();maybe_read();}
void set_available(bool available){if(!ui.panel)return;ui.available=available;enable_controls();maybe_read();}
void refresh_battery(){if(!ui.panel||ui.closing||!ui.active||!ui.expanded)return;ui.refresh.request(true);maybe_read();}
HWND window() noexcept{return ui.panel;}
bool battery_expanded() noexcept{return ui.expanded;}
int cpu_extra_height() noexcept{return extra_height();}
unsigned cooling_interval_ms() noexcept{return settings::cooling_interval_ms();}
bool busy() noexcept{return ui.busy();}
HANDLE worker_handle() noexcept{return ui.busy()?ui.worker.native_handle():nullptr;}
void finish(){if(ui.busy())finish_impl();}
void begin_close(){ui.closing=true;ui.read_initial.store(false,std::memory_order_release);ui.cpu_pending=false;ui.refresh.cancel();if(ui.panel)enable_controls();}
void cancel_close(){ui.closing=false;ui.read_initial.store(ui.active,std::memory_order_release);if(ui.panel){enable_controls();if(ui.active&&ui.expanded)ui.refresh.request(true);}}
void join(){if(ui.worker.joinable())ui.worker.join();}
}
