#pragma once
#include "dark_ui.hpp"
#include "preferences_store.hpp"
#include "settings_panel.hpp"
#include "ui_status.hpp"
#include "controls/Audio.h"
#include "controls/Radio.h"
#include "controls/Performance.h"
#include "controls/SystemActions.h"
#include "controls/gpu_telemetry.hpp"
#include "predator/profiles.hpp"
#include "predator/sensors.hpp"
#include "predator/battery.hpp"
#include "../common/ipc_names.hpp"
#include "predator/wmi.hpp"
#include <shellapi.h>
#include <thread>
#include <atomic>
#include <vector>
#include <set>
namespace controls_panel {
inline constexpr UINT audio_message=WM_APP+110,radio_message=WM_APP+111,sample_message=WM_APP+112;
inline constexpr int wifi_id=1101,bt_id=1102,touch_id=1103,mic_id=1104,brightness_id=1105,step_id=1106,project_id=1107,hz_id=1108,volume_id=1109,mute_id=1110,output_id=1111,input_id=1112,performance_id=1113;
inline int brightness(std::optional<unsigned> requested={}){
 predator::Wmi w(L"ROOT\\WMI");auto items=w.query(L"SELECT CurrentBrightness, InstanceName FROM WmiMonitorBrightness WHERE Active=TRUE");
 if(items.empty())return -1;
 auto value=predator::wmi_number(items.front().Get(),L"CurrentBrightness");if(value>100)return -1;
 if(!requested||*requested==value)return static_cast<int>(value);
 auto name=predator::wmi_text(items.front().Get(),L"InstanceName");
 auto methods=w.query(L"SELECT * FROM WmiMonitorBrightnessMethods WHERE Active=TRUE");
 for(auto& item:methods){if(predator::wmi_text(item.Get(),L"InstanceName")!=name)continue;auto path=predator::wmi_text(item.Get(),L"__PATH");if(path.empty())continue;
  predator::WmiObject cls,signature,in,out;auto svc=w.services();
  struct B{BSTR v;explicit B(const wchar_t* p):v(SysAllocString(p)){}~B(){SysFreeString(v);}} cn(L"WmiMonitorBrightnessMethods"),method(L"WmiSetBrightness"),object(path.c_str());
  predator::hr_check(svc->GetObject(cn.v,0,nullptr,cls.GetAddressOf(),nullptr),"Brightness class");
  predator::hr_check(cls->GetMethod(method.v,0,signature.GetAddressOf(),nullptr),"Brightness method");
  predator::hr_check(signature->SpawnInstance(0,in.GetAddressOf()),"Brightness input");
  VARIANT arg{};arg.vt=VT_UI4;arg.ulVal=0;predator::hr_check(in->Put(L"Timeout",0,&arg,0),"Brightness timeout");
  arg.vt=VT_UI1;arg.bVal=static_cast<BYTE>(*requested);predator::hr_check(in->Put(L"Brightness",0,&arg,0),"Brightness value");
  predator::hr_check(svc->ExecMethod(object.v,method.v,0,nullptr,in.Get(),out.GetAddressOf(),nullptr),"Brightness apply");
  if(out&&predator::wmi_number(out.Get(),L"ReturnValue")!=0)return -1;
  auto verified=w.query(L"SELECT CurrentBrightness FROM WmiMonitorBrightness WHERE Active=TRUE");if(verified.empty())return -1;
  auto actual=predator::wmi_number(verified.front().Get(),L"CurrentBrightness");return actual<=100?static_cast<int>(actual):-1;
 }return -1;
}
inline std::wstring percent(int n){return n<0?L"—":std::to_wstring(n)+L" %";}
inline std::wstring temp(std::optional<uint16_t> n){return n?std::to_wstring(*n)+L" °C":L"—";}
inline std::wstring watts(std::optional<unsigned> mw){if(!mw)return L"—";wchar_t b[32]{};swprintf_s(b,L"%.1f W",*mw/1000.0);return b;}
inline std::wstring gib(unsigned long long n){wchar_t b[32]{};swprintf_s(b,L"%.1f",n/1073741824.0);return b;}
struct Panel{
 HWND panel{},parent{};HFONT font{},values{};int dpi=96;bool shown=false,expanded=false,updating=false;WPARAM generation=0;std::atomic<bool> sample_active{false},performance_active{false};std::thread worker;
 Audio::Session audio;Radios::Session radios;Performance::Meter meter;
 HWND battery{},battery_detail{},bar{},wifi{},bt{},touchpad{},mic{},bright{},bright_value{},step{},projection{},frequency{},volume{},volume_value{},mute{},output{},input{},performance{};
 std::array<HWND,9> metrics{};std::vector<unsigned> rates;std::wstring display_name;std::optional<bool> touch_enabled;int display_brightness=-1;unsigned brightness_step=2;std::optional<unsigned> pending_brightness;
 struct Sample{SYSTEM_POWER_STATUS sys{};bool valid=false;std::optional<predator::PowerSource> source;predator::BatteryTelemetry battery;predator::Sensors sensors;gpu_telemetry::Sample gpu;int brightness=-1;bool brightness_read=false,write=false;} sample;
 int px(int v)const{return MulDiv(v,dpi,96);}
 int height()const{return expanded?506:386;}
 HWND add(const wchar_t* cls,const wchar_t* t,DWORD style,int x,int y,int width,int ht,int id=0){auto h=dark_ui::create_control(0,cls,t,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|style,px(x),px(y),px(width),px(ht),panel,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!h)throw std::runtime_error("Controls window");SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);dark_ui::attach(h,cls,style);return h;}
 HWND label(const wchar_t* t,int x,int y,int w,int h=20,DWORD style=0){return add(L"STATIC",t,style,x,y,w,h);}
 HWND combo(int id,int x,int y,int w){return add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,x,y,w,30,id);}
 HWND button(const wchar_t* t,int id,int x,int y,int w,gdi_engine::Glyph glyph=gdi_engine::Glyph::Count,gdi_engine::ActionIconPainter painter=nullptr){gdi_engine::ActionPresentation p;p.custom_glyph=glyph;p.painter=painter;p.show_icon=glyph!=gdi_engine::Glyph::Count||painter;p.layout.icon_size=18;p.layout.padding=4;auto h=gdi_engine::create_action_button(panel,id,t,p);if(!h)throw std::runtime_error("Controls button");gdi_engine::place(h,px(x),px(y),px(w),px(30));SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return h;}
 void state_button(HWND h,gdi_engine::Glyph glyph,int state,gdi_engine::ActionIconPainter painter=nullptr){gdi_engine::ActionPresentation p;p.custom_glyph=glyph;p.painter=painter;p.show_icon=true;p.layout.icon_size=18;p.layout.padding=4;p.selected=state==1;gdi_engine::set_action_presentation(h,p);EnableWindow(h,state>=0);}
 static void set(HWND h,const std::wstring& s){wchar_t old[256]{};GetWindowTextW(h,old,256);if(s!=old)SetWindowTextW(h,s.c_str());}
 static void append(HWND h,const wchar_t* s){SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));}
 static int selected(HWND h){return static_cast<int>(SendMessageW(h,CB_GETCURSEL,0,0));}
 static void select(HWND h,int n){SendMessageW(h,CB_SETCURSEL,n,0);}
 static void slider(HWND h,int n){if(n>=0)SendMessageW(h,TBM_SETPOS,TRUE,n);EnableWindow(h,n>=0);}
 void create(HWND p,HFONT f,HFONT v,int d,int top){
  parent=p;font=f;values=v;dpi=d;WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"PredatorNative.Controls";
  if(!RegisterClassW(&wc))throw std::runtime_error("Controls class");
  panel=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"",WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS,0,px(top),px(618),px(height()),p,nullptr,wc.hInstance,this);if(!panel)throw std::runtime_error("Controls panel");
  battery=label(L"Batería —",26,7,288,30);SendMessageW(battery,WM_SETFONT,reinterpret_cast<WPARAM>(values),TRUE);
  battery_detail=label(L"—",26,38,565,20);bar=gdi_engine::create_progress(panel,1120,0,100,0);gdi_engine::place(bar,px(26),px(62),px(566),px(10));
  wifi=button(L"Wi-Fi",wifi_id,16,86,143,gdi_engine::Glyph::Wifi);bt=button(L"Bluetooth",bt_id,163,86,143,gdi_engine::Glyph::Bluetooth);
  touchpad=button(L"Touchpad",touch_id,310,86,143,gdi_engine::Glyph::Count,dark_ui::icon_painter<dark_ui::PG::OsdTouchpadEnabled>);mic=button(L"Micrófono",mic_id,457,86,145,gdi_engine::Glyph::Count,dark_ui::icon_painter<dark_ui::PG::OsdMicActive>);
  label(L"Pantalla",26,132,260);label(L"Audio",323,132,260);label(L"Brillo",26,155,270);label(L"Volumen",323,155,270);
  bright=add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,26,177,205,26,brightness_id);bright_value=label(L"—",235,177,60,26,SS_RIGHT);
  volume=add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,323,177,205,26,volume_id);volume_value=label(L"—",532,177,60,26,SS_RIGHT);
  label(L"Incremento",26,207,115);step=combo(step_id,145,204,150);for(unsigned n=1;n<=20;++n)append(step,(std::to_wstring(n)+L" %").c_str());
  mute=button(L"Silenciar",mute_id,323,204,269,gdi_engine::Glyph::Count,dark_ui::icon_painter<dark_ui::PG::OsdMicMuted>);
  label(L"Proyección",26,238,269);projection=combo(project_id,26,258,269);for(auto x:{L"Solo pantalla del PC",L"Duplicar",L"Extender",L"Solo segunda pantalla"})append(projection,x);
  label(L"Salida de audio",323,238,269);output=combo(output_id,323,258,269);
  label(L"Frecuencia",26,291,269);frequency=combo(hz_id,26,310,269);
  label(L"Entrada de audio",323,291,269);input=combo(input_id,323,310,269);
  // The collapsed page ends immediately after the expandable section header.
  performance=button(L"Rendimiento ▾",performance_id,16,350,586,gdi_engine::Glyph::Activity);
  const wchar_t* names[]={L"CPU · uso",L"GPU · uso",L"RAM",L"VRAM",L"CPU · temperatura",L"GPU · temperatura",L"Sistema · temperatura",L"CPU · potencia",L"GPU · potencia"};
  for(int i=0;i<9;++i){auto x=16+(i%3)*197,y=386+(i/3)*38;metrics[i]=label(std::wstring(names[i]).append(L": —").c_str(),x+8,y,185,34);ShowWindow(metrics[i],SW_HIDE);}
  layout();
 }
 void layout(){if(!panel)return;SetWindowPos(panel,nullptr,0,0,px(618),px(height()),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);SetWindowTextW(performance,expanded?L"Rendimiento ▴":L"Rendimiento ▾");for(auto h:metrics)ShowWindow(h,expanded?SW_SHOW:SW_HIDE);SendMessageW(parent,settings_panel::layout_changed_message,0,0);InvalidateRect(panel,nullptr,TRUE);}
 void refresh_audio(bool devices){updating=true;if(devices){auto update=[&](HWND h,const auto& list,int index){SendMessageW(h,CB_RESETCONTENT,0,0);for(auto& d:list)append(h,d.name.c_str());select(h,index);EnableWindow(h,!list.empty());};update(output,audio.Devices(),audio.Selected());update(input,audio.Inputs(),audio.SelectedInput());}
  auto v=audio.Read();if(GetCapture()!=volume)slider(volume,v.volume);set(volume_value,percent(v.volume));EnableWindow(mute,v.volume>=0);set(mute,v.muted?L"Activar sonido":L"Silenciar");state_button(mic,gdi_engine::Glyph::Count,v.mic<0?-1:!v.mic,v.mic==0?dark_ui::icon_painter<dark_ui::PG::OsdMicMuted>:dark_ui::icon_painter<dark_ui::PG::OsdMicActive>);updating=false;}
 void refresh_radios(){state_button(wifi,gdi_engine::Glyph::Wifi,radios.Read(false));state_button(bt,gdi_engine::Glyph::Bluetooth,radios.Read(true));if(radios.Busy()){EnableWindow(wifi,FALSE);EnableWindow(bt,FALSE);}}
 void refresh_display(){updating=true;select(projection,SystemActions::Projection());rates.clear();display_name.clear();SendMessageW(frequency,CB_RESETCONTENT,0,0);
  DISPLAY_DEVICEW dev{};dev.cb=sizeof(dev);for(DWORD i=0;EnumDisplayDevicesW(nullptr,i,&dev,0);++i){if(dev.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE){display_name=dev.DeviceName;break;}dev.cb=sizeof(dev);}
  if(!display_name.empty()){DEVMODEW current{};current.dmSize=sizeof(current);if(EnumDisplaySettingsW(display_name.c_str(),ENUM_CURRENT_SETTINGS,&current)){std::set<unsigned> unique;DEVMODEW mode{};mode.dmSize=sizeof(mode);for(DWORD i=0;EnumDisplaySettingsW(display_name.c_str(),i,&mode);++i){if(mode.dmPelsWidth==current.dmPelsWidth&&mode.dmPelsHeight==current.dmPelsHeight&&mode.dmBitsPerPel==current.dmBitsPerPel&&mode.dmDisplayFrequency>1)unique.insert(mode.dmDisplayFrequency);mode.dmSize=sizeof(mode);}for(auto n:unique){if(n==current.dmDisplayFrequency)select(frequency,static_cast<int>(rates.size()));rates.push_back(n);append(frequency,(std::to_wstring(n)+L" Hz").c_str());}auto it=std::find(rates.begin(),rates.end(),current.dmDisplayFrequency);select(frequency,it==rates.end()?-1:static_cast<int>(it-rates.begin()));}}
  EnableWindow(frequency,rates.size()>1);updating=false;
 }
 void request(bool read_brightness=false){if(!shown||worker.joinable())return;sample_active=true;const bool perf=expanded;auto requested=pending_brightness;pending_brightness.reset();auto target=panel;auto serial=generation;
  worker=std::thread([this,perf,read_brightness,requested,target,serial]{Sample next;next.valid=GetSystemPowerStatus(&next.sys)!=FALSE;try{predator::ComSession com;
   if(sample_active){try{next.source=predator::profile_status().source;}catch(...){}}
   if(sample_active){try{next.battery=predator::read_battery_telemetry();}catch(...){}}
   if(sample_active&&(read_brightness||requested)){next.brightness_read=true;next.write=requested.has_value();try{next.brightness=brightness(requested);}catch(...){}}
   if(perf&&sample_active&&performance_active){
    for(auto channel:{predator::SensorChannel::CpuTemperature,predator::SensorChannel::GpuTemperature,predator::SensorChannel::SystemTemperature}){if(!sample_active||!performance_active)break;try{predator::update_sensor(next.sensors,channel,predator::read_sensor(channel,&performance_active));}catch(...){}}
    if(sample_active&&performance_active)next.gpu=gpu_telemetry::read();}
  }catch(...){}sample=std::move(next);PostMessageW(target,sample_message,serial,0);});
 }
 void apply_sample(){if(worker.joinable())worker.join();if(!shown)return;auto& s=sample;
  set(battery,s.valid&&s.sys.BatteryLifePercent<=100?L"Batería "+std::to_wstring(s.sys.BatteryLifePercent)+L" %":L"Batería —");SendMessageW(bar,PBM_SETPOS,s.valid&&s.sys.BatteryLifePercent<=100?s.sys.BatteryLifePercent:0,0);
  std::wstring info=s.source?predator::power_source_name(*s.source):L"Fuente —";info+=L" · ";if(s.battery.flow)info+=*s.battery.flow==predator::BatteryFlow::Charging?L"Cargando":*s.battery.flow==predator::BatteryFlow::Discharging?L"Descargando":L"En reposo";else info+=L"Sin estado";
  if(s.battery.rate_mw){wchar_t b[40]{};swprintf_s(b,L" · %.1f W",*s.battery.rate_mw/1000.0);info+=b;}
  if(s.valid&&s.sys.BatteryLifeTime!=DWORD(-1)){auto m=s.sys.BatteryLifeTime/60;info+=L" · "+std::to_wstring(m/60)+L" h "+std::to_wstring(m%60)+L" min";}set(battery_detail,info);
  if(s.brightness_read){display_brightness=s.brightness;if(GetCapture()!=bright)slider(bright,display_brightness);set(bright_value,percent(display_brightness));if(s.write&&display_brightness<0)ui_status::show(parent,L"No se pudo aplicar el brillo");}
  if(expanded){auto m=meter.Read();set(metrics[0],L"CPU · uso: "+percent(m.cpu));set(metrics[1],L"GPU · uso: "+percent(s.gpu.utilization?static_cast<int>(*s.gpu.utilization):-1));set(metrics[2],L"RAM: "+(m.ram<0?std::wstring(L"—"):gib(m.used)+L"/"+gib(m.total)+L" GB"));set(metrics[3],L"VRAM: "+(s.gpu.used&&s.gpu.total?gib(*s.gpu.used)+L"/"+gib(*s.gpu.total)+L" GB":L"—"));set(metrics[4],L"CPU: "+temp(s.sensors.cpu_c));set(metrics[5],L"GPU: "+temp(s.sensors.gpu_c?s.sensors.gpu_c:s.gpu.temperature?std::optional<uint16_t>(static_cast<uint16_t>(*s.gpu.temperature)):std::nullopt));set(metrics[6],L"Sistema: "+temp(s.sensors.auxiliary_c));set(metrics[7],L"CPU · potencia: —");set(metrics[8],L"GPU · potencia: "+watts(s.gpu.milliwatts));}
  if(pending_brightness)request();
 }
 void touch_state(unsigned state){touch_enabled=state==0?std::nullopt:std::optional<bool>(state==2);set(touchpad,state==2?L"Touchpad activo":state==1?L"Touchpad bloqueado":L"Touchpad…");state_button(touchpad,gdi_engine::Glyph::Count,state==1?1:0,state==1?dark_ui::icon_painter<dark_ui::PG::OsdTouchpadDisabled>:dark_ui::icon_painter<dark_ui::PG::OsdTouchpadEnabled>);}
 void show(bool b){if(!panel||shown==b)return;shown=b;if(b){performance_active=expanded;++generation;ShowWindow(panel,SW_SHOW);updating=true;try{brightness_step=preferences_store::load().brightness_step;}catch(...){}select(step,static_cast<int>(brightness_step)-1);SendMessageW(bright,TBM_SETTICFREQ,brightness_step,0);SendMessageW(bright,TBM_SETLINESIZE,0,brightness_step);SendMessageW(bright,TBM_SETPAGESIZE,0,brightness_step);EnableWindow(bright,FALSE);refresh_display();audio.Open(panel,audio_message,generation);refresh_audio(true);radios.Open(panel,radio_message,generation);refresh_radios();DWORD_PTR observed=0;if(auto host=FindWindowW(predator_ipc::hotkeys_window,nullptr))SendMessageTimeoutW(host,predator_ipc::touchpad_get_message,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,150,&observed);touch_state(static_cast<unsigned>(observed));meter.Reset();updating=false;request(true);SetTimer(panel,1,expanded?2000:15000,nullptr);}
  else{sample_active=false;performance_active=false;KillTimer(panel,1);pending_brightness.reset();audio.Close();radios.Close();ShowWindow(panel,SW_HIDE);}}
 ~Panel(){sample_active=false;performance_active=false;if(worker.joinable())worker.join();audio.Close();radios.Close();Radios::Shutdown();}
 void command(int id,int code){if(updating||!shown)return;
  if(code==BN_CLICKED){if(id==wifi_id||id==bt_id){radios.Toggle(id==bt_id);refresh_radios();}else if(id==mic_id){auto v=audio.Read();if(v.mic>=0&&FAILED(audio.Mic(v.mic==0)))ui_status::show(parent,L"No se pudo cambiar el micrófono");refresh_audio(false);}
   else if(id==touch_id){ShellExecuteW(parent,L"open",L"ms-settings:devices-touchpad",nullptr,nullptr,SW_SHOWNORMAL);}
   else if(id==mute_id){if(FAILED(audio.Mute(!audio.Read().muted)))ui_status::show(parent,L"No se pudo cambiar el audio");refresh_audio(false);}
   else if(id==performance_id){expanded=!expanded;performance_active=expanded;meter.Reset();layout();KillTimer(panel,1);SetTimer(panel,1,expanded?2000:15000,nullptr);if(expanded)request();}
  }
  if(code==CBN_SELCHANGE){int index=-1;if(id==step_id){index=selected(step);if(index>=0&&index<20){brightness_step=index+1;preferences_store::save_brightness_step(brightness_step);SendMessageW(bright,TBM_SETLINESIZE,0,brightness_step);SendMessageW(bright,TBM_SETPAGESIZE,0,brightness_step);}}
   else if(id==project_id){if(SystemActions::SetProjection(selected(projection))!=ERROR_SUCCESS)ui_status::show(parent,L"Proyección no disponible");refresh_display();}
   else if(id==hz_id){index=selected(frequency);if(index>=0&&static_cast<size_t>(index)<rates.size()){DEVMODEW mode{};mode.dmSize=sizeof(mode);if(EnumDisplaySettingsW(display_name.c_str(),ENUM_CURRENT_SETTINGS,&mode)){mode.dmFields=DM_DISPLAYFREQUENCY;mode.dmDisplayFrequency=rates[index];if(ChangeDisplaySettingsExW(display_name.c_str(),&mode,nullptr,CDS_TEST,nullptr)!=DISP_CHANGE_SUCCESSFUL||ChangeDisplaySettingsExW(display_name.c_str(),&mode,nullptr,CDS_UPDATEREGISTRY,nullptr)!=DISP_CHANGE_SUCCESSFUL)ui_status::show(parent,L"Frecuencia no disponible");}refresh_display();}}
   else if(id==output_id||id==input_id){auto hr=id==output_id?audio.Select(selected(output)):audio.SelectInput(selected(input));if(FAILED(hr))ui_status::show(parent,L"No se pudo seleccionar el dispositivo");refresh_audio(true);}
  }
 }
 void scroll(HWND h,int code){if(!shown||updating)return;int value=static_cast<int>(SendMessageW(h,TBM_GETPOS,0,0));if(h==volume){set(volume_value,percent(value));if(FAILED(audio.Volume(value)))refresh_audio(false);}else if(h==bright){set(bright_value,percent(value));if(code!=TB_THUMBTRACK){pending_brightness=static_cast<unsigned>(value);request();}}}
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}auto self=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(!self)return DefWindowProcW(h,m,w,l);try{switch(m){
 case WM_ERASEBKGND:return dark_ui::erase(h,w);
 case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);for(RECT r: {RECT{self->px(16),0,self->px(602),self->px(80)},RECT{self->px(16),self->px(125),self->px(305),self->px(345)},RECT{self->px(313),self->px(125),self->px(602),self->px(345)}})dark_ui::rounded(dc,r,self->px(8),dark_ui::bg,dark_ui::line);EndPaint(h,&ps);return 0;}
 case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:return dark_ui::colors(m,w,l);
 case WM_COMMAND:self->command(LOWORD(w),HIWORD(w));return 0;
 case WM_HSCROLL:self->scroll(reinterpret_cast<HWND>(l),LOWORD(w));return 0;
 case WM_TIMER:if(w==1){self->request();if(!FindWindowW(predator_ipc::hotkeys_window,nullptr))self->refresh_audio(false);}return 0;
 case audio_message:if(self->shown&&w==self->generation){if(l)self->audio.RefreshDevices();self->refresh_audio(l!=0);}return 0;
 case radio_message:if(self->shown&&w==self->generation){self->refresh_radios();if(FAILED(self->radios.Error()))ui_status::show(self->parent,L"Radio no disponible");}return 0;
 
 case sample_message:if(w==self->generation&&self->shown)self->apply_sample();else {if(self->worker.joinable())self->worker.join();if(self->shown)self->request(true);}return 0;
 }}catch(...){ui_status::show(self->parent,L"Control no disponible");return 0;}return DefWindowProcW(h,m,w,l);}
};
}
