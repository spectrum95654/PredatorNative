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
#include "rgb_preferences.hpp"
#include "predator/lighting.hpp"
#include "predator/keyboard.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
using namespace predator;
namespace {
constexpr int APPLY=100, TIMER_SWITCH=101;
constexpr UINT TIMER_DONE=WM_APP+1;
constexpr int PICK_GLOBAL=300, PICK_ZONE=310, PICK_AUX=320;
constexpr std::array<LedEffect,9> effects{LedEffect::Static,LedEffect::Breathing,LedEffect::Neon,LedEffect::OperatingMode,LedEffect::Wave,LedEffect::Shifting,LedEffect::Zoom,LedEffect::Meteor,LedEffect::Twinkling};
constexpr const wchar_t* effect_names[]={L"Estático",L"Respiración",L"Neón",L"Modo operativo (experimental)",L"Onda",L"Desplazamiento",L"Zoom",L"Meteoro",L"Destellos"};
struct Row { HWND enabled{},effect{},brightness{},speed{},direction{},color{},picker{}; int previous_effect=-1; LedColor dynamic_color{0,174,199}; };
struct Ui { Row keyboard{}; std::array<Row,2> aux{}; std::array<HWND,4> zone_enabled{},zone_color{},zone_picker{}; HWND timer{},apply{},direction_label{},zone_label{}; std::optional<unsigned> timer_state; bool timer_busy=false,timer_reading=false,close_pending=false; std::thread timer_worker; struct TimerResult {bool ok=false; unsigned seconds=0; bool changed=false;} timer_result; HardwarePreferences saved; HFONT font{},heading{}; int dpi=96; std::filesystem::path file; } ui;
struct Handle { HANDLE h=nullptr; ~Handle(){if(h)CloseHandle(h);} };
std::filesystem::path config_path(){DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);if(!n)throw std::runtime_error("LOCALAPPDATA unavailable");std::wstring s(n,L'\0');DWORD got=GetEnvironmentVariableW(L"LOCALAPPDATA",s.data(),n);if(!got||got>=n)throw std::runtime_error("LOCALAPPDATA unavailable");s.resize(got);return std::filesystem::path(s)/L"PredatorNative"/L"RGB"/L"settings.ini";}
void log_result(const std::filesystem::path& p,const std::string& message,const wchar_t* logname=L"last_restore.log") noexcept {try{std::filesystem::create_directories(p.parent_path());SYSTEMTIME t{};GetLocalTime(&t);std::ofstream f(p.parent_path()/logname,std::ios::trunc);f<<t.wYear<<'-'<<t.wMonth<<'-'<<t.wDay<<' '<<t.wHour<<':'<<t.wMinute<<':'<<t.wSecond<<' '<<message<<'\n';}catch(...){}}
// Same global hardware mutex as the existing libraries; nested acquisition is recursive on Windows.
void apply_lights(const HardwarePreferences& p){auto c=rgb::canonical_rgb(p);if(c.lights.empty())return;ComSession com;set_lights(c.lights);}
int restore(const std::filesystem::path& file){try{OperationLock lock;if(!std::filesystem::exists(file))return 0;auto p=load_hardware_preferences(file);rgb::validate_rgb(p);std::string result;bool ok=true;try{apply_lights(p);result="RGB: OK (no color readback)";}catch(const std::exception& e){ok=false;result=std::string("RGB ERROR (may be partial): ")+e.what();}if(p.keyboard_timeout){std::ostringstream trace;try{ComSession com;set_keyboard_timeout(*p.keyboard_timeout,&trace);result+="; timer: verified";}catch(const std::exception& e){ok=false;result+=std::string("; TIMER ERROR: ")+e.what();}result+="\n"+trace.str();}log_result(file,result);return ok?0:2;}catch(const std::exception& e){log_result(file,std::string("ERROR: ")+e.what());return 2;}catch(...){log_result(file,"ERROR: unknown failure");return 2;}}
int px(int n){return MulDiv(n,ui.dpi,96);}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0,DWORD ex=0){auto hnd=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|style,px(x),px(y),px(w),px(h),parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!hnd)throw std::runtime_error("Cannot create control");SendMessageW(hnd,WM_SETFONT,reinterpret_cast<WPARAM>(ui.font),TRUE);return hnd;}
void add(HWND c,const wchar_t* s){SendMessageW(c,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));}
void select(HWND c,int n){SendMessageW(c,CB_SETCURSEL,n,0);}
int selected(HWND c){return static_cast<int>(SendMessageW(c,CB_GETCURSEL,0,0));}
void set_num(HWND h,unsigned n){SetWindowTextW(h,std::to_wstring(n).c_str());}
std::wstring text(HWND h){int n=GetWindowTextLengthW(h);if(n<0||n>64)throw std::invalid_argument("Input too long");std::wstring s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
unsigned number(HWND h){auto s=text(h);if(s.empty()||s.size()>3||s.find_first_not_of(L"0123456789")!=std::wstring::npos)throw std::invalid_argument("Invalid numeric value");return static_cast<unsigned>(std::stoul(s));}
LedColor color(HWND h){auto s=text(h);if(s.size()!=6||s.find_first_not_of(L"0123456789abcdefABCDEF")!=std::wstring::npos)throw std::invalid_argument("Color must be RRGGBB (6 hex digits)");auto n=std::stoul(s,nullptr,16);return {static_cast<uint8_t>(n>>16),static_cast<uint8_t>(n>>8),static_cast<uint8_t>(n)};}
void set_color(HWND h,LedColor c){wchar_t b[7]{};swprintf_s(b,L"%02X%02X%02X",unsigned(c.r),unsigned(c.g),unsigned(c.b));SetWindowTextW(h,b);}
bool checked(HWND h){return SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;}
void check(HWND h,bool on){SendMessageW(h,BM_SETCHECK,on?BST_CHECKED:BST_UNCHECKED,0);}
void visible(HWND h,bool yes){ShowWindow(h,yes?SW_SHOW:SW_HIDE);}
void sync_row(Row& r,bool normalize){
 int e=selected(r.effect);bool enabled=checked(r.enabled),dyn=e>0&&e!=3;
 bool wave=e>=0&&e<static_cast<int>(effects.size())&&rgb::has_direction(effects[e]);
 bool stat=e==0;
 EnableWindow(r.effect,enabled);EnableWindow(r.speed,enabled&&dyn);EnableWindow(r.direction,enabled&&wave);visible(r.direction,wave);
 EnableWindow(r.brightness,enabled&&e!=3&&(&r!=&ui.aux[0]));EnableWindow(r.color,enabled&&stat);EnableWindow(r.picker,enabled&&stat);
 visible(r.color,stat && (&r!=&ui.keyboard));visible(r.picker,stat && (&r!=&ui.keyboard));
 if(!wave)select(r.direction,0);
 if(normalize){if(!dyn)set_num(r.speed,0);else if(r.previous_effect==0||r.previous_effect==3)set_num(r.speed,1);if(e==3)set_num(r.brightness,0);else if(r.previous_effect==3)set_num(r.brightness,50);if(e!=r.previous_effect&&dyn)r.dynamic_color={0,174,199};}
 if(&r==&ui.aux[0])SetWindowTextW(r.brightness,L"—");
 r.previous_effect=e;
}
void sync_keyboard(bool normalize){
 auto& r=ui.keyboard;sync_row(r,normalize);bool stat=selected(r.effect)==0;
 EnableWindow(r.color,FALSE);EnableWindow(r.picker,FALSE);visible(r.color,false);visible(r.picker,false);
 visible(ui.direction_label,selected(r.effect)==4);visible(ui.zone_label,stat);
 for(size_t i=0;i<4;++i){bool active=checked(r.enabled)&&stat&&checked(ui.zone_enabled[i]);EnableWindow(ui.zone_enabled[i],checked(r.enabled)&&stat);EnableWindow(ui.zone_color[i],active);EnableWindow(ui.zone_picker[i],active);visible(ui.zone_enabled[i],stat);visible(ui.zone_color[i],stat);visible(ui.zone_picker[i],stat);}
}
void populate_row(Row& r,const LedSettings& l,bool enabled){check(r.enabled,enabled);for(size_t j=0;j<effects.size();++j)if(l.effect==effects[j])select(r.effect,static_cast<int>(j));set_num(r.brightness,l.brightness);set_num(r.speed,l.speed);select(r.direction,static_cast<int>(l.direction));set_color(r.color,l.color);if(l.effect!=LedEffect::Static)r.dynamic_color=l.color;}
void populate(const HardwarePreferences& p){auto z=rgb::expand(p);bool enabled=false;size_t first=0;for(size_t i=0;i<4;++i)if(z[i].enabled){if(!enabled)first=i;enabled=true;}for(size_t i=0;i<4;++i)if(z[i].enabled&&z[i].light.effect!=LedEffect::Static){first=i;break;}populate_row(ui.keyboard,z[first].light,enabled);bool dynamic=z[first].light.effect!=LedEffect::Static;bool legacy=false;try{(void)rgb::canonical_rgb(p);}catch(const std::invalid_argument&){legacy=true;}for(size_t i=0;i<4;++i){check(ui.zone_enabled[i],!enabled||dynamic||z[i].enabled);set_color(ui.zone_color[i],z[i].light.color);if(!dynamic&&z[i].enabled&&z[i].light.brightness!=z[first].light.brightness)legacy=true;}sync_keyboard(false);for(size_t i=0;i<2;++i){populate_row(ui.aux[i],z[i+4].light,z[i+4].enabled);sync_row(ui.aux[i],false);}ui.timer_state=p.keyboard_timeout;if(legacy)log_result(ui.file,"Legacy RGB preferences require review; no hardware writes",L"last_apply.log");}
LedSettings read_row(const Row& r,LedTarget target,unsigned mask,bool read_color){int e=selected(r.effect);if(e<0||e>=static_cast<int>(effects.size())||selected(r.direction)<0)throw std::invalid_argument("Invalid effect or direction");return {target,mask,effects[e],target==LedTarget::Button?rgb::button_brightness(effects[e]):e==3?0:number(r.brightness),e==0||e==3?0:number(r.speed),rgb::has_direction(effects[e])?static_cast<unsigned>(selected(r.direction)):0u,e==3?LedColor{0,0,0}:e!=0?r.dynamic_color:read_color?color(r.color):LedColor{0,0,0}};}
HardwarePreferences collect_ui(){auto z=rgb::empty_zones();if(checked(ui.keyboard.enabled)){auto l=read_row(ui.keyboard,LedTarget::Keyboard,15,selected(ui.keyboard.effect)!=0);bool any=false;for(size_t i=0;i<4;++i){if(l.effect==LedEffect::Static&&!checked(ui.zone_enabled[i]))continue;z[i].enabled=true;any=true;z[i].light=l;z[i].light.mask=1u<<i;if(l.effect==LedEffect::Static)z[i].light.color=color(ui.zone_color[i]);}if(!any)throw std::invalid_argument("Seleccione al menos una zona estática");}for(size_t i=0;i<2;++i)if(checked(ui.aux[i].enabled)){z[i+4].enabled=true;z[i+4].light=read_row(ui.aux[i],i==0?LedTarget::Button:LedTarget::Lid,1,true);}return rgb::collect(z,ui.saved.keyboard_timeout);}
// The native Windows color dialog is created only when requested. Cancel never changes the field.
void choose_color(HWND parent,HWND edit){
 static COLORREF custom[16]{};
 LedColor initial{255,255,255};try{initial=color(edit);}catch(const std::invalid_argument&){}
 CHOOSECOLORW cc{};cc.lStructSize=sizeof(cc);cc.hwndOwner=parent;cc.rgbResult=RGB(initial.r,initial.g,initial.b);cc.lpCustColors=custom;cc.Flags=CC_RGBINIT|CC_FULLOPEN;
 if(ChooseColorW(&cc))set_color(edit,{GetRValue(cc.rgbResult),GetGValue(cc.rgbResult),GetBValue(cc.rgbResult)});
 else if(auto error=CommDlgExtendedError())throw std::runtime_error("Color dialog error: "+std::to_string(error));
}
void title_font(HWND h){SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(ui.heading),TRUE);}
void make_row(HWND h,Row& r,const wchar_t* name,int y,int id,bool keyboard){
 r.enabled=control(h,L"BUTTON",name,BS_AUTOCHECKBOX|WS_TABSTOP,16,y,143,24,id+10);
 r.effect=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,163,y,184,250,id);
 for(size_t j=0;j<(keyboard?9u:4u);++j)add(r.effect,effect_names[j]);
 r.brightness=control(h,L"EDIT",L"",ES_NUMBER|WS_TABSTOP|ES_CENTER,357,y,53,24,0,WS_EX_CLIENTEDGE);
 r.speed=control(h,L"EDIT",L"",ES_NUMBER|WS_TABSTOP|ES_CENTER,420,y,53,24,0,WS_EX_CLIENTEDGE);
 r.direction=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,483,y,131,110);
 add(r.direction,L"Izquierda");add(r.direction,L"Derecha");
 r.color=control(h,L"EDIT",L"",ES_UPPERCASE|WS_TABSTOP|ES_CENTER,483,y,68,24,0,WS_EX_CLIENTEDGE);
 r.picker=control(h,L"BUTTON",L"Elegir",WS_TABSTOP,557,y,57,24,keyboard?PICK_GLOBAL:PICK_AUX+id-201);
 SendMessageW(r.color,EM_SETLIMITTEXT,6,0);SendMessageW(r.brightness,EM_SETLIMITTEXT,3,0);SendMessageW(r.speed,EM_SETLIMITTEXT,2,0);
}
void timer_display(){
 const wchar_t* text=ui.timer_busy?(ui.timer_reading?L"Leyendo...":L"Aplicando..."):!ui.timer_state?L"Sin verificar":*ui.timer_state?L"Activado (30 s)":L"Desactivado";
 SetWindowTextW(ui.timer,text);InvalidateRect(ui.timer,nullptr,TRUE);
}
void start_timer(HWND h,std::optional<unsigned> requested){
 if(ui.timer_busy)return;
 auto file=ui.file;auto saved=ui.saved;
 ui.timer_busy=true;ui.timer_reading=!requested;EnableWindow(ui.timer,FALSE);EnableWindow(ui.apply,FALSE);timer_display();
 try{ui.timer_worker=std::thread([h,file,saved,requested]() mutable {
  Ui::TimerResult result{};std::ostringstream trace;
  try{trace<<"Requested: "<<(requested?std::to_string(*requested):"read")<<" s\n";ComSession com;OperationLock lock;
   if(requested){set_keyboard_timeout(*requested,&trace);result.seconds=*requested;result.ok=true;saved.keyboard_timeout=*requested;std::filesystem::create_directories(file.parent_path());save_hardware_preferences(file,saved);result.seconds=*requested;result.changed=true;}
   else result.seconds=read_keyboard(&trace).timeout;
   result.ok=true;log_result(file,trace.str()+(requested?"Timer: verified and saved":"Timer: initial read verified"),requested?L"last_timer.log":L"last_timer_read.log");
  }catch(const std::exception& e){log_result(file,trace.str()+std::string("TIMER ERROR: ")+e.what(),requested?L"last_timer.log":L"last_timer_read.log");}
  catch(...){log_result(file,"TIMER ERROR: unknown failure",requested?L"last_timer.log":L"last_timer_read.log");}
  ui.timer_result=result;PostMessageW(h,TIMER_DONE,0,0);
 });}catch(...){ui.timer_busy=false;EnableWindow(ui.timer,TRUE);EnableWindow(ui.apply,TRUE);timer_display();throw;}
}
void finish_timer(HWND h){
 if(ui.timer_worker.joinable())ui.timer_worker.join();
 auto r=ui.timer_result;ui.timer_busy=false;
 if(r.ok){ui.timer_state=r.seconds;if(r.changed)ui.saved.keyboard_timeout=r.seconds;}else ui.timer_state.reset();
 EnableWindow(ui.timer,TRUE);EnableWindow(ui.apply,TRUE);timer_display();if(ui.close_pending)DestroyWindow(h);
}
void draw_timer(const DRAWITEMSTRUCT& d){
 auto dc=d.hDC;auto rc=d.rcItem;FillRect(dc,&rc,GetSysColorBrush(COLOR_WINDOW));
 bool on=ui.timer_state.value_or(ui.saved.keyboard_timeout.value_or(0))==30;bool disabled=(d.itemState&ODS_DISABLED)!=0;
 COLORREF bg=on&&!disabled&&ui.timer_state?GetSysColor(COLOR_HIGHLIGHT):GetSysColor(COLOR_3DSHADOW);
 HBRUSH brush=CreateSolidBrush(bg);auto old=SelectObject(dc,brush);auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
 int x=rc.left+px(4),y=rc.top+px(5),w=px(36),ht=px(20);
 RoundRect(dc,x,y,x+w,y+ht,ht,ht);SelectObject(dc,old);DeleteObject(brush);
 auto thumb=CreateSolidBrush(GetSysColor(COLOR_WINDOW));old=SelectObject(dc,thumb);int k=on?x+w-px(16):x+px(4);Ellipse(dc,k,y+px(4),k+px(12),y+px(16));SelectObject(dc,old);DeleteObject(thumb);SelectObject(dc,pen);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,GetSysColor(disabled?COLOR_GRAYTEXT:COLOR_WINDOWTEXT));auto f=SelectObject(dc,ui.font);wchar_t label[64]{};GetWindowTextW(d.hwndItem,label,64);rc.left+=px(46);DrawTextW(dc,label,-1,&rc,DT_LEFT|DT_VCENTER|DT_SINGLELINE);SelectObject(dc,f);if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&d.rcItem);
}
void make_ui(HWND h){
 ui.font=CreateFontW(-px(12),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 ui.heading=CreateFontW(-px(16),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 if(!ui.font||!ui.heading)throw std::runtime_error("Cannot create font");
 title_font(control(h,L"STATIC",L"PredatorRGB V0.5.5 PHN16-73",0,16,12,598,24));
 control(h,L"STATIC",L"By Abel Elias Ledo Amachi",0,16,38,598,18);
 control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,62,598,2);
 control(h,L"STATIC",L"Elemento",0,16,76,143,18);control(h,L"STATIC",L"Efecto",0,163,76,184,18);
 control(h,L"STATIC",L"Brillo %",0,357,76,53,18);control(h,L"STATIC",L"Velocidad",0,420,76,63,18);
 ui.direction_label=control(h,L"STATIC",L"Dirección",0,483,76,131,18);
 make_row(h,ui.keyboard,L"Teclado",98,200,true);
 ui.zone_label=control(h,L"STATIC",L"Colores por zona",0,16,134,598,18);
 const wchar_t* names[]={L"Zona 01",L"Zona 02",L"Zona 03",L"Zona 04"};
 for(size_t i=0;i<4;++i){int x=16+static_cast<int>(i)*150;
  ui.zone_enabled[i]=control(h,L"BUTTON",names[i],BS_AUTOCHECKBOX|WS_TABSTOP,x,156,65,24,230+static_cast<int>(i));
  ui.zone_color[i]=control(h,L"EDIT",L"",ES_UPPERCASE|WS_TABSTOP|ES_CENTER,x+65,156,55,24,0,WS_EX_CLIENTEDGE);
  ui.zone_picker[i]=control(h,L"BUTTON",L"...",WS_TABSTOP,x+122,156,25,24,PICK_ZONE+static_cast<int>(i));
  SendMessageW(ui.zone_color[i],EM_SETLIMITTEXT,6,0);
 }
 control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,194,598,2);
 control(h,L"STATIC",L"Iluminación adicional",0,16,206,330,18);
 control(h,L"STATIC",L"Color estático",0,483,206,131,18);
 make_row(h,ui.aux[0],L"Botón de perfiles",230,201,false);
 make_row(h,ui.aux[1],L"Logotipo exterior",262,202,false);
 control(h,L"STATIC",L"",SS_ETCHEDHORZ,16,300,598,2);
 control(h,L"STATIC",L"Apagar teclado tras 30 s de inactividad",0,16,317,382,24);
 ui.timer=control(h,L"BUTTON",L"Sin verificar",BS_OWNERDRAW|WS_TABSTOP,414,310,200,30,TIMER_SWITCH);
 ui.apply=control(h,L"BUTTON",L"Aplicar y guardar RGB",BS_DEFPUSHBUTTON|WS_TABSTOP,414,352,200,30,APPLY);
 {OperationLock lock;ui.saved=load_hardware_preferences(ui.file);populate(ui.saved);}
 timer_display();
 // Start a one-shot read after window creation; the message loop stays responsive.
 PostMessageW(h,WM_APP+2,0,0);
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){try{switch(msg){case WM_CTLCOLORSTATIC:{auto dc=reinterpret_cast<HDC>(w);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,GetSysColor(IsWindowEnabled(reinterpret_cast<HWND>(l))?COLOR_WINDOWTEXT:COLOR_GRAYTEXT));return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));}case WM_CREATE:make_ui(h);return 0;case WM_APP+2:start_timer(h,{});return 0;case TIMER_DONE:finish_timer(h);return 0;case WM_DRAWITEM:if(LOWORD(w)==TIMER_SWITCH){draw_timer(*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}break;case WM_CLOSE:if(ui.timer_busy){ui.close_pending=true;EnableWindow(h,FALSE);return 0;}DestroyWindow(h);return 0;case WM_COMMAND:{int id=LOWORD(w);auto code=HIWORD(w);if(id==200&&code==CBN_SELCHANGE){sync_keyboard(true);return 0;}if(id==210&&code==BN_CLICKED){sync_keyboard(false);return 0;}if(id>=230&&id<=233&&code==BN_CLICKED){sync_keyboard(false);return 0;}if(id>=201&&id<=202&&code==CBN_SELCHANGE){sync_row(ui.aux[id-201],true);return 0;}if(id>=211&&id<=212&&code==BN_CLICKED){sync_row(ui.aux[id-211],false);return 0;}
 if(code==BN_CLICKED){if(id==PICK_GLOBAL){choose_color(h,ui.keyboard.color);return 0;}if(id>=PICK_ZONE&&id<PICK_ZONE+4){choose_color(h,ui.zone_color[id-PICK_ZONE]);return 0;}if(id>=PICK_AUX&&id<PICK_AUX+2){choose_color(h,ui.aux[id-PICK_AUX].color);return 0;}}
 if(id==APPLY&&code==BN_CLICKED&&!ui.timer_busy){auto p=collect_ui();OperationLock lock;std::filesystem::create_directories(ui.file.parent_path());apply_lights(p);save_hardware_preferences(ui.file,p);ui.saved=p;SetWindowTextW(ui.apply,L"Aplicar y guardar RGB");log_result(ui.file,"RGB: applied and saved (no color readback)",L"last_apply.log");return 0;}
 if(id==TIMER_SWITCH&&code==BN_CLICKED&&!ui.timer_busy){unsigned current=ui.timer_state.value_or(ui.saved.keyboard_timeout.value_or(0));start_timer(h,current==30?0u:30u);return 0;}break;}case WM_DESTROY:if(ui.timer_worker.joinable())ui.timer_worker.join();PostQuitMessage(0);return 0;}}catch(const std::exception& e){
 log_result(ui.file,std::string("ERROR: ")+e.what(),L"last_apply.log");
 if(msg==WM_CREATE)return -1;
 if(msg==WM_COMMAND){if(LOWORD(w)==APPLY)SetWindowTextW(ui.apply,L"Reintentar RGB");}
 return 0;
}return DefWindowProcW(h,msg,w,l);}
int gui(HINSTANCE inst){Handle gate{CreateMutexW(nullptr,FALSE,L"Local\\PredatorRGB_GUI_PHN16_73")};if(!gate.h)throw std::runtime_error("Cannot create instance gate");if(GetLastError()==ERROR_ALREADY_EXISTS)return 0;ui.dpi=static_cast<int>(GetDpiForSystem());WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);wc.lpszClassName=L"PredatorRGB.Native";if(!RegisterClassW(&wc))throw std::runtime_error("RegisterClass failed");RECT rect{0,0,px(630),px(398)};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;AdjustWindowRectEx(&rect,style,FALSE,0);HWND h=CreateWindowExW(0,wc.lpszClassName,L"PredatorRGB",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,inst,nullptr);if(!h){if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);return 2;}
 const DWM_WINDOW_CORNER_PREFERENCE corner=DWMWCP_ROUND;
 (void)DwmSetWindowAttribute(h,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
 ShowWindow(h,SW_SHOW);MSG m{};BOOL r;while((r=GetMessageW(&m,nullptr,0,0))>0){if(!IsDialogMessageW(h,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}if(ui.timer_worker.joinable())ui.timer_worker.join();if(ui.font)DeleteObject(ui.font);if(ui.heading)DeleteObject(ui.heading);return r<0?2:static_cast<int>(m.wParam);}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int){bool silent=false;try{int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(!args)return 2;silent=argc==2&&std::wstring(args[1])==L"--restore";bool valid=argc==1||silent;LocalFree(args);if(!valid)return 2;ui.file=config_path();if(silent)return restore(ui.file);SetProcessDPIAware();INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&icc);return gui(inst);}catch(const std::exception& e){if(!ui.file.empty())log_result(ui.file,std::string("ERROR: ")+e.what(),silent?L"last_restore.log":L"last_apply.log");return 2;}}
