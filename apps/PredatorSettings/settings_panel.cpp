#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <cwchar>
#include <optional>
#include <string>
#include <thread>
#include <stdexcept>
#include <utility>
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
constexpr int SELECT=100;
constexpr std::array<const wchar_t*,settings::count> names{L"Modo gráfico (MUX)",L"Límite de carga al 80 %",L"Carga USB apagado",L"Overdrive LCD"};
constexpr const wchar_t* mux_choices[]={L"Optimus",L"Solo NVIDIA",L"Automático"};
constexpr const wchar_t* battery_choices[]={L"100 %",L"80 %"};
constexpr const wchar_t* usb_choices[]={L"Desactivada",L"Hasta 10 % de batería",L"Hasta 20 % de batería",L"Hasta 30 % de batería"};
constexpr const wchar_t* display_choices[]={L"Desactivado",L"Activado"};
struct State {std::optional<int> value;bool writable=false;std::wstring error;};
struct Result {std::array<State,settings::count> state{};std::wstring health=L"No disponible",health_error,operation_error;bool success=false;};
struct Row {HWND selection{},readback{};};
struct Ui {
 std::array<Row,settings::count> rows{};HWND health{},status{},detail{};HFONT font{};int dpi=96;HWND panel{};
 std::thread worker;Result result{},shown{};int task=-1;bool ready=false,closing=false,available=false,active=false,initial_started=false;
 bool busy()const noexcept{return worker.joinable();}
} ui;

int px(int n){return MulDiv(n,ui.dpi,96);}
std::wstring wide(const char* s){if(!s||!*s)return L"Error desconocido";int n=MultiByteToWideChar(CP_UTF8,0,s,-1,nullptr,0);if(n<=0)return L"Error de comunicación";std::wstring out(static_cast<size_t>(n),L'\0');MultiByteToWideChar(CP_UTF8,0,s,-1,out.data(),n);out.resize(static_cast<size_t>(n-1));return out;}
const wchar_t* choice_name(unsigned i,int v){if(!settings::valid(static_cast<Field>(i),v))return L"Sin verificar";switch(static_cast<Field>(i)){case Field::Mux:return mux_choices[v];case Field::Battery:return battery_choices[v];case Field::Usb:return usb_choices[v];case Field::Overdrive:return display_choices[v];}return L"Sin verificar";}
State read_one(Field f){State s;try{switch(f){
 case Field::Mux:{const auto m=read_mux();s.value=settings::mux_index(m.configured);s.writable=m.capabilities==7;if(!s.writable)s.error=L"Capacidades MUX inesperadas; escritura bloqueada.";break;}
 case Field::Battery:s.value=read_battery_limit().limited()?1:0;s.writable=true;break;
 case Field::Usb:s.value=settings::usb_index(read_usb_charge());s.writable=true;break;
 case Field::Overdrive:s.value=read_overdrive()?1:0;s.writable=true;break;
 }}catch(const std::exception& e){s.value.reset();s.writable=false;s.error=wide(e.what());if(s.error.find(L"0x80041003")!=std::wstring::npos||s.error.find(L"0x80070005")!=std::wstring::npos)s.error+=L" (acceso denegado; comprueba permisos WMI).";}return s;}
void write_one(Field f,int v){if(!settings::valid(f,v))throw std::invalid_argument("Invalid setting");switch(f){case Field::Mux:set_mux(settings::mux_mode(v));break;case Field::Battery:set_battery_limit(v==1);break;case Field::Usb:set_usb_charge(settings::usb_mode(v));break;case Field::Overdrive:set_overdrive(v==1);break;}}
void run_work(int index,int requested,Result previous){
 // Worker owns its result; UI reads it only after join.
 Result r=std::move(previous);r.success=false;r.operation_error.clear();
 try{ComSession com;OperationLock lock;require_supported_machine();if(index<0){
  for(unsigned i=0;i<settings::count;++i)r.state[i]=read_one(static_cast<Field>(i));
  r.health=L"No disponible";r.health_error.clear();try{auto b=read_battery_health();if(b.health_percent){wchar_t text[64]{};swprintf_s(text,64,L"%.1f %% de capacidad original",*b.health_percent);r.health=text;}}catch(const std::exception& e){r.health_error=wide(e.what());}
  r.success=true;for(const auto& s:r.state)if(!s.value)r.success=false;
 }else{
  const auto f=static_cast<Field>(index);const auto i=static_cast<unsigned>(index);
  auto before=read_one(f);r.state[i]=before;
  if(!before.value||!before.writable){r.operation_error=L"Escritura bloqueada: estado o capacidades sin verificar.";}
  else if(*before.value==requested){r.success=true;}
  else{
   try{write_one(f,requested);}catch(const std::exception& e){r.operation_error=wide(e.what());}
   r.state[i]=read_one(f);const auto& observed=r.state[i];
   r.success=r.operation_error.empty()&&observed.value&&*observed.value==requested;
   if(!r.success&&r.operation_error.empty())r.operation_error=L"La lectura posterior no confirmó el valor solicitado.";
  }
 }}catch(const std::exception& e){r.operation_error=wide(e.what());if(index<0){for(auto& s:r.state)s=State{};r.health=L"No disponible";r.health_error.clear();}else r.state[static_cast<unsigned>(index)]=State{};}
 ui.result=std::move(r);
}
HWND control(HWND h,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0,DWORD ex=0){auto c=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(height),h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!c)throw std::runtime_error("CreateWindowExW failed");SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(ui.font),TRUE);dark_ui::attach(c,cls,style);return c;}
int selected(unsigned i){return static_cast<int>(SendMessageW(ui.rows[i].selection,CB_GETCURSEL,0,0));}
bool is_switch(unsigned i){return i==1||i==3;}
void enable_controls(){
 const bool blocked=ui.busy()||ui.closing||!ui.available||!ui.active;
 for(unsigned i=0;i<settings::count;++i){auto& row=ui.rows[i];const auto& state=ui.shown.state[i];const bool pending=ui.busy()&&(ui.task<0||ui.task==static_cast<int>(i));const bool known=state.value.has_value()&&!pending;
  ShowWindow(row.selection,known?SW_SHOW:SW_HIDE);EnableWindow(row.selection,known&&!blocked&&state.writable);
  const wchar_t* msg=pending?(ui.task<0?L"Consultando hardware...":L"Verificando ajuste..."):!ui.initial_started?L"Consultando hardware...":!known?L"Sin verificar":!state.writable?L"Solo lectura":L"";
  SetWindowTextW(row.readback,msg);ShowWindow(row.readback,(!known||!state.writable)?SW_SHOW:SW_HIDE);
 }
}
void populate(int index){for(unsigned i=0;i<settings::count;++i){if(index>=0&&static_cast<unsigned>(index)!=i)continue;const auto& state=ui.shown.state[i];auto c=ui.rows[i].selection;if(is_switch(i)){SetWindowTextW(c,state.value?choice_name(i,*state.value):L"");InvalidateRect(c,nullptr,TRUE);}else SendMessageW(c,CB_SETCURSEL,state.value?*state.value:-1,0);}SetWindowTextW(ui.health,ui.shown.health.c_str());}
void draw_switch(const DRAWITEMSTRUCT& d){
 auto dc=d.hDC;int dc_state=SaveDC(dc);auto rc=d.rcItem;FillRect(dc,&rc,dark_ui::brush());const auto v=ui.shown.state[d.CtlID-SELECT].value;if(!v){if(dc_state)RestoreDC(dc,dc_state);return;}
 bool on=*v!=0,disabled=(d.itemState&ODS_DISABLED)!=0;SetDCBrushColor(dc,(on&&!disabled?dark_ui::blue:dark_ui::line));auto old=SelectObject(dc,GetStockObject(DC_BRUSH));auto pen=SelectObject(dc,GetStockObject(NULL_PEN));int x=rc.left+px(4),y=rc.top+px(5),w=px(36),ht=px(20);RoundRect(dc,x,y,x+w,y+ht,ht,ht);SetDCBrushColor(dc,dark_ui::white);int k=on?x+w-px(16):x+px(4);Ellipse(dc,k,y+px(4),k+px(12),y+px(16));SelectObject(dc,old);SelectObject(dc,pen);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,(disabled?dark_ui::disabled:dark_ui::fg));auto f=SelectObject(dc,ui.font);rc.left+=px(46);DrawTextW(dc,choice_name(d.CtlID-SELECT,*v),-1,&rc,DT_LEFT|DT_VCENTER|DT_SINGLELINE);SelectObject(dc,f);if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&d.rcItem);if(dc_state)RestoreDC(dc,dc_state);
}
void show_details(){std::wstring text=ui.shown.operation_error;for(unsigned i=0;i<settings::count;++i){const auto& s=ui.shown.state[i];if(!s.error.empty()){if(!text.empty())text+=L"\r\n";text+=names[i];text+=L": ";text+=s.error;}}if(!ui.shown.health_error.empty()){if(!text.empty())text+=L"\r\n";text+=L"Salud batería: ";text+=ui.shown.health_error;}SetWindowTextW(ui.detail,text.c_str());ShowWindow(ui.detail,text.empty()?SW_HIDE:SW_SHOW);}
void start(int index,int requested=0){if(ui.busy()||ui.closing||!ui.available||(index>=0&&!ui.active))return;if(index>=0){if(index>=static_cast<int>(settings::count))return;const auto& s=ui.shown.state[static_cast<unsigned>(index)];if(!settings::can_apply(static_cast<Field>(index),s.value,requested,false,s.writable))return;}ui.task=index;ui.worker=std::thread(run_work,index,requested,ui.shown);SetWindowTextW(ui.status,index<0?L"Consultando hardware...":L"Aplicando y verificando...");enable_controls();SendMessageW(GetParent(ui.panel),work_started_message,0,0);}
void finish_impl(){ui.worker.join();ui.shown=std::move(ui.result);const int index=ui.task;ui.task=-1;if(ui.closing)return;populate(index);show_details();const wchar_t* text=L"Lectura incompleta. Consulta el diagnóstico.";if(ui.shown.success)text=index==0?L"MUX confirmado. Reinicia Windows si corresponde.":L"";else if(index>=0)text=L"Operación no confirmada. Se muestra la última lectura.";SetWindowTextW(ui.status,text);enable_controls();}
void make_ui(HWND h){
 control(h,L"STATIC",L"",SS_ETCHEDVERT,272,10,2,188);
 for(unsigned i=0;i<settings::count;++i){const int x=i%2?286:16,y=i<2?10:83,w=i%2?218:244;control(h,L"STATIC",names[i],0,x,y,w,20);auto& row=ui.rows[i];
  if(is_switch(i))row.selection=control(h,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,x,y+24,w,30,SELECT+static_cast<int>(i));
  else{row.selection=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,x,y+24,w,152,SELECT+static_cast<int>(i));for(int j=0;j<(i==0?3:4);++j)SendMessageW(row.selection,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(choice_name(i,j)));}
  row.readback=control(h,L"STATIC",L"Consultando hardware...",SS_CENTERIMAGE,x,y+55,w,20);ShowWindow(row.selection,SW_HIDE);
 }
 control(h,L"STATIC",L"Salud de batería",0,16,206,244,20);ui.health=control(h,L"STATIC",L"Consultando...",0,286,206,218,20);control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,243,488,2);ui.status=control(h,L"STATIC",L"",0,16,250,488,25);ui.detail=control(h,L"EDIT",L"",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,16,275,488,24,0,WS_EX_CLIENTEDGE);ShowWindow(ui.detail,SW_HIDE);ui.ready=true;enable_controls();}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){try{switch(msg){case WM_CREATE:make_ui(h);return 0;case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);case WM_COMMAND:{if(LOWORD(w)==timer_switch_id)return SendMessageW(GetParent(h),msg,w,l);if(!ui.ready||ui.closing||ui.busy()||!ui.available||!ui.active)return 0;const int id=LOWORD(w),code=HIWORD(w);auto source=reinterpret_cast<HWND>(l);if(id>=SELECT&&id<SELECT+static_cast<int>(settings::count)&&source==ui.rows[id-SELECT].selection&&IsWindowEnabled(source)){const unsigned i=id-SELECT;if(is_switch(i)&&code==BN_CLICKED){const auto v=ui.shown.state[i].value;if(v)start(i,1-*v);}else if(!is_switch(i)){if(code==CBN_SELENDOK||(code==CBN_SELCHANGE&&!SendMessageW(source,CB_GETDROPPEDSTATE,0,0)))start(i,selected(i));else if(code==CBN_SELENDCANCEL)populate(i);}return 0;}break;}case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);if(d.CtlType==ODT_COMBOBOX){dark_ui::draw_combo_item(d);return TRUE;}if(d.CtlID==timer_switch_id)return SendMessageW(GetParent(h),msg,w,l);if(d.CtlID==SELECT+1||d.CtlID==SELECT+3){draw_switch(d);return TRUE;}break;}case WM_DESTROY:ui.ready=false;ui.closing=true;return 0;}}
 catch(const std::exception& e){if(msg==WM_CREATE)return -1;SetWindowTextW(ui.detail,wide(e.what()).c_str());ShowWindow(ui.detail,SW_SHOW);SetWindowTextW(ui.status,L"No se pudo iniciar la operación.");enable_controls();return 0;}return DefWindowProcW(h,msg,w,l);}
void maybe_read(){if(ui.available&&!ui.closing&&!ui.initial_started&&!ui.busy()){ui.initial_started=true;try{start(-1);}catch(const std::exception& e){SetWindowTextW(ui.detail,wide(e.what()).c_str());ShowWindow(ui.detail,SW_SHOW);SetWindowTextW(ui.status,L"No se pudo iniciar la lectura. Vuelve a abrir la aplicación.");enable_controls();}}}
}
HWND create(HWND parent,HFONT font,int dpi){ui.font=font;ui.dpi=dpi;WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=dark_ui::brush();wc.lpszClassName=L"PredatorSettings.HardwarePanel";if(!RegisterClassW(&wc))throw std::runtime_error("Cannot register hardware panel");ui.panel=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"",WS_CHILD|WS_CLIPCHILDREN,0,px(105),px(520),px(301),parent,nullptr,wc.hInstance,nullptr);if(!ui.panel)throw std::runtime_error("Cannot create hardware panel");return ui.panel;}
void show(bool active){ui.active=active;ShowWindow(ui.panel,active?SW_SHOW:SW_HIDE);enable_controls();maybe_read();}
void set_available(bool available){if(!ui.panel)return;ui.available=available;enable_controls();maybe_read();}
bool busy() noexcept{return ui.busy();}
HANDLE worker_handle() noexcept{return ui.busy()?ui.worker.native_handle():nullptr;}
void finish(){if(ui.busy())finish_impl();}
void begin_close(){ui.closing=true;if(ui.panel)enable_controls();}
void cancel_close(){ui.closing=false;if(ui.panel)enable_controls();}
void join(){if(ui.worker.joinable())ui.worker.join();}
}
