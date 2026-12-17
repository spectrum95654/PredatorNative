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
#include "controls/gpu_model.hpp"
#include <GDIPopup.hpp>
#include <GDIList.hpp>
#include <memory>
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
inline constexpr int wifi_id=1101,bt_id=1102,touch_id=1103,mic_id=1104,brightness_id=1105,step_id=1106,project_id=1107,hz_id=1108,volume_id=1109,mute_id=1110,output_id=1111,input_id=1112,performance_id=1113,drr_id=1114;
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
// Reuse the original EliteHotKeys sound/mute painters, backed by GDIEngine.
inline void sound_icon(HDC dc,RECT r,COLORREF ink,COLORREF paper) noexcept{int n=r.right-r.left;gdi_engine::GlyphCanvas g(dc,(r.left+r.right)/2,(r.top+r.bottom)/2,n,ink,paper);g.path({{3,9},{7,9},{13,4},{13,20},{7,15},{3,15},{3,9}});g.curve(16,8,{{19,10},{19,14},{16,16}});g.curve(19,5,{{24,9},{24,15},{19,19}});}
inline void mute_icon(HDC dc,RECT r,COLORREF ink,COLORREF paper) noexcept{int n=r.right-r.left;gdi_engine::GlyphCanvas g(dc,(r.left+r.right)/2,(r.top+r.bottom)/2,n,ink,paper);g.path({{3,9},{7,9},{13,4},{13,20},{7,15},{3,15},{3,9}});g.line(16,9,22,15);g.line(22,9,16,15);}
struct Panel{
 HWND panel{},parent{};HFONT font{},values{};int dpi=96;bool shown=false,expanded=false,updating=false,touch_pending=false,display_busy=false;WPARAM generation=0;unsigned perf_serial=0;std::atomic<bool> sample_active{false},performance_active{false};std::thread worker;
 Audio::Session audio;Radios::Session radios;Performance::Meter meter;std::shared_ptr<gpu_telemetry::Meter> gpu_meter;
 HWND battery{},battery_flow{},battery_detail{},battery_rate{},battery_time{},bar{},wifi{},bt{},touchpad{},mic{},bright{},bright_value{},step{},projection{},frequency{},drr{},volume{},volume_value{},mute{},output{},input{},performance{};
 std::array<HWND,4> metric_values{},metric_bars{};std::array<HWND,3> temperatures{};
 std::vector<unsigned> rates;std::wstring display_name;std::optional<bool> touch_enabled;SystemActions::DynamicRefresh dynamic_refresh{};
 int display_brightness=-1;unsigned brightness_step=2;std::optional<unsigned> pending_brightness;
 ULONGLONG battery_tick=0;
 struct Sample{SYSTEM_POWER_STATUS sys{};bool valid=false;std::optional<predator::PowerSource> source;predator::BatteryTelemetry battery;predator::Sensors sensors;gpu_telemetry::Sample gpu;int brightness=-1;bool brightness_read=false,write=false;bool performance=false;unsigned perf_tag=0;} sample;
 int px(int v)const{return MulDiv(v,dpi,96);}
 int height()const{return expanded?482:340;}
 HWND add(const wchar_t* cls,const wchar_t* t,DWORD style,int x,int y,int width,int ht,int id=0){auto h=dark_ui::create_control(0,cls,t,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|style,px(x),px(y),px(width),px(ht),panel,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!h)throw std::runtime_error("Controls window");SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);dark_ui::attach(h,cls,style);return h;}
 HWND label(const wchar_t* t,int x,int y,int w,int h=20,DWORD style=0){return add(L"STATIC",t,style,x,y,w,h);}
 HWND combo(int id,int x,int y,int w){return add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,x,y,w,30,id);}
 HWND button(const wchar_t* t,int id,int x,int y,int w,gdi_engine::Glyph glyph=gdi_engine::Glyph::Count,gdi_engine::ActionIconPainter painter=nullptr,int h=30,bool icon_only=false){
  gdi_engine::ActionPresentation p;p.custom_glyph=glyph;p.painter=painter;p.show_icon=glyph!=gdi_engine::Glyph::Count||painter;p.show_text=!icon_only;p.layout.icon_size=18;p.layout.padding=4;
  auto control=gdi_engine::create_action_button(panel,id,t,p);if(!control)throw std::runtime_error("Controls button");gdi_engine::place(control,px(x),px(y),px(w),px(h));SendMessageW(control,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return control;
 }
 void state_button(HWND h,gdi_engine::Glyph glyph,int state,gdi_engine::ActionIconPainter painter=nullptr,bool icon_only=true){
  gdi_engine::ActionPresentation p;p.custom_glyph=glyph;p.painter=painter;p.show_icon=true;p.show_text=!icon_only;p.layout.icon_size=18;p.layout.padding=4;p.selected=state==1;if(!icon_only)p.layout.alignment=gdi_engine::ActionAlignment::Start;gdi_engine::set_action_presentation(h,p);EnableWindow(h,state>=0);
 }
 HWND progress(int id,int x,int y,int w,int h,bool green=false){
  gdi_engine::ProgressOptions options;options.label=gdi_engine::ProgressLabel::Hidden;if(green)options.status=gdi_engine::ProgressStatus::Success;
  auto control=gdi_engine::create_progress(panel,id,0,100,0,options);if(!control)throw std::runtime_error("Controls progress");gdi_engine::place(control,px(x),px(y),px(w),px(h));return control;
 }
 static void set(HWND h,const std::wstring& s){wchar_t old[256]{};GetWindowTextW(h,old,256);if(s!=old)SetWindowTextW(h,s.c_str());}
 static void append(HWND h,const wchar_t* s){SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));}
 static int selected(HWND h){return static_cast<int>(SendMessageW(h,CB_GETCURSEL,0,0));}
 static void select(HWND h,int n){SendMessageW(h,CB_SETCURSEL,n,0);}
 static void slider(HWND h,int n){if(n>=0)SendMessageW(h,TBM_SETPOS,TRUE,n);EnableWindow(h,n>=0);}
 void create(HWND p,HFONT f,HFONT v,int d,int top){
  parent=p;font=f;values=v;dpi=d;WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"PredatorNative.Controls";
  if(!RegisterClassW(&wc))throw std::runtime_error("Controls class");
  panel=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"",WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS,0,px(top),px(618),px(height()),p,nullptr,wc.hInstance,this);if(!panel)throw std::runtime_error("Controls panel");
  // Approved design: one battery surface with four icon-only buttons,
  // two compact display/audio columns, expandable two-by-two performance.
  battery=label(L"—",83,9,245,30);SendMessageW(battery,WM_SETFONT,reinterpret_cast<WPARAM>(values),TRUE);
  battery_flow=label(L"—",83,39,274,20);
  bar=progress(1120,28,60,562,6,true);
  battery_detail=label(L"—",44,72,290,20);
  battery_rate=label(L"—",347,72,85,20,SS_RIGHT);
  battery_time=label(L"—",440,72,150,20,SS_RIGHT);
  wifi=button(L"Wi-Fi",wifi_id,402,10,42,gdi_engine::Glyph::Wifi,nullptr,42,true);
  bt=button(L"Bluetooth",bt_id,450,10,42,gdi_engine::Glyph::Bluetooth,nullptr,42,true);
  touchpad=button(L"Touchpad",touch_id,498,10,42,gdi_engine::Glyph::Count,dark_ui::icon_painter<dark_ui::PG::OsdTouchpadEnabled>,42,true);
  mic=button(L"Micrófono",mic_id,546,10,42,gdi_engine::Glyph::Count,dark_ui::icon_painter<dark_ui::PG::OsdMicActive>,42,true);
  label(L"Pantalla",53,116,155);bright_value=label(L"—",214,116,40,20,SS_RIGHT);
  step=button(L"Incremento de brillo",step_id,264,118,32,gdi_engine::Glyph::Count,dark_ui::icon_painter<dark_ui::PG::ActionGear>,32,true);
  bright=add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,57,162,207,26,brightness_id);
  label(L"Audio",349,116,155);volume_value=label(L"—",532,116,58,20,SS_RIGHT);
  mute=button(L"Silenciar audio",mute_id,326,159,32,gdi_engine::Glyph::Count,sound_icon,32,true);
  volume=add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,370,162,220,26,volume_id);
  projection=combo(project_id,53,201,240);for(auto x:{L"Solo pantalla del PC",L"Duplicar",L"Extender",L"Solo segunda pantalla"})append(projection,x);
  output=combo(output_id,349,201,241);
  drr=button(L"Frecuencia dinámica",drr_id,24,246,26,gdi_engine::Glyph::Refresh,nullptr,30,true);
  frequency=combo(hz_id,53,246,240);
  input=combo(input_id,349,246,241);
  performance=button(L"Rendimiento ▾",performance_id,22,306,574,gdi_engine::Glyph::Activity);
  const int mx[]={29,315,29,315},my[]={342,342,390,390};
  for(int i=0;i<4;++i){metric_values[i]=label(L"—",mx[i]+123,my[i],150,22,SS_RIGHT);metric_bars[i]=progress(1130+i,mx[i],my[i]+25,273,6);ShowWindow(metric_values[i],SW_HIDE);ShowWindow(metric_bars[i],SW_HIDE);}
  for(int i=0;i<3;++i){temperatures[i]=label(L"—",i==0?50:i==1?241:430,448,155,24);ShowWindow(temperatures[i],SW_HIDE);}
  layout();
 }
 void layout(){if(!panel)return;SetWindowPos(panel,nullptr,0,0,px(618),px(height()),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
  set(performance,expanded?L"Rendimiento ▴":L"Rendimiento ▾");state_button(performance,gdi_engine::Glyph::Activity,expanded?1:0,nullptr,false);
  for(auto h:metric_values)ShowWindow(h,expanded?SW_SHOW:SW_HIDE);for(auto h:metric_bars)ShowWindow(h,expanded?SW_SHOW:SW_HIDE);for(auto h:temperatures)ShowWindow(h,expanded?SW_SHOW:SW_HIDE);
  SendMessageW(parent,settings_panel::layout_changed_message,0,0);InvalidateRect(panel,nullptr,FALSE);
 }
 void refresh_audio(bool devices){updating=true;if(devices){auto update=[&](HWND h,const auto& list,int index){SendMessageW(h,CB_RESETCONTENT,0,0);for(auto& d:list)append(h,d.name.c_str());select(h,index);EnableWindow(h,!list.empty());};update(output,audio.Devices(),audio.Selected());update(input,audio.Inputs(),audio.SelectedInput());}
  auto v=audio.Read();if(GetCapture()!=volume)slider(volume,v.volume);set(volume_value,percent(v.volume));set(mute,v.muted?L"Activar sonido":L"Silenciar audio");state_button(mute,gdi_engine::Glyph::Count,v.volume<0?-1:v.muted?1:0,v.muted?mute_icon:sound_icon);
  set(mic,v.mic<0?L"Micrófono no disponible":v.mic?L"Micrófono activo":L"Micrófono silenciado");state_button(mic,gdi_engine::Glyph::Count,v.mic,v.mic==0?dark_ui::icon_painter<dark_ui::PG::OsdMicMuted>:dark_ui::icon_painter<dark_ui::PG::OsdMicActive>);updating=false;
 }
 void refresh_radios(){state_button(wifi,gdi_engine::Glyph::Wifi,radios.Read(false));state_button(bt,gdi_engine::Glyph::Bluetooth,radios.Read(true));if(radios.Busy()){EnableWindow(wifi,FALSE);EnableWindow(bt,FALSE);}}
 void refresh_display(){if(display_busy)return;updating=true;select(projection,SystemActions::Projection());rates.clear();display_name.clear();SendMessageW(frequency,CB_RESETCONTENT,0,0);
  DISPLAY_DEVICEW dev{};dev.cb=sizeof(dev);for(DWORD i=0;EnumDisplayDevicesW(nullptr,i,&dev,0);++i){if(dev.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE){display_name=dev.DeviceName;break;}dev.cb=sizeof(dev);}
  if(!display_name.empty()){DEVMODEW current{};current.dmSize=sizeof(current);if(EnumDisplaySettingsW(display_name.c_str(),ENUM_CURRENT_SETTINGS,&current)){std::set<unsigned> unique;DEVMODEW mode{};mode.dmSize=sizeof(mode);for(DWORD i=0;EnumDisplaySettingsW(display_name.c_str(),i,&mode);++i){if(mode.dmPelsWidth==current.dmPelsWidth&&mode.dmPelsHeight==current.dmPelsHeight&&mode.dmBitsPerPel==current.dmBitsPerPel&&mode.dmDisplayFrequency>1)unique.insert(mode.dmDisplayFrequency);mode.dmSize=sizeof(mode);}for(auto n:unique){if(n==current.dmDisplayFrequency)select(frequency,static_cast<int>(rates.size()));rates.push_back(n);append(frequency,(L"Frecuencia · "+std::to_wstring(n)+L" Hz").c_str());}auto it=std::find(rates.begin(),rates.end(),current.dmDisplayFrequency);select(frequency,it==rates.end()?-1:static_cast<int>(it-rates.begin()));}}
  EnableWindow(frequency,rates.size()>1);dynamic_refresh=SystemActions::ReadDynamicRefresh(display_name.c_str());set(drr,dynamic_refresh.enabled?L"Desactivar frecuencia dinámica":L"Activar frecuencia dinámica");state_button(drr,gdi_engine::Glyph::Refresh,dynamic_refresh.enabled?1:0);EnableWindow(drr,dynamic_refresh.can_change);updating=false;
 }
 void request(bool read_brightness=false){if(!shown||worker.joinable())return;sample_active=true;const bool perf=expanded;auto requested=pending_brightness;pending_brightness.reset();auto target=panel;auto serial=generation;auto gpu=gpu_meter;auto perf_tag=perf_serial;
  worker=std::thread([this,perf,gpu,read_brightness,requested,target,serial,perf_tag]{Sample next;next.perf_tag=perf_tag;next.valid=GetSystemPowerStatus(&next.sys)!=FALSE;try{predator::ComSession com;
   const auto now=GetTickCount64();const bool read_battery=read_brightness||!battery_tick||now-battery_tick>=15000||(next.valid&&sample.valid&&next.sys.ACLineStatus!=sample.sys.ACLineStatus);
   next.source=sample.source;next.battery=sample.battery;
   if(sample_active&&read_battery){next.source.reset();try{next.source=predator::profile_status().source;}catch(...){}try{next.battery=predator::read_battery_telemetry(false);}catch(...){next.battery={};}battery_tick=now;}
   if(sample_active&&(read_brightness||requested)){next.brightness_read=true;next.write=requested.has_value();try{next.brightness=brightness(requested);}catch(...){}}
   if(perf&&sample_active&&performance_active&&gpu){
    try{next.gpu=gpu->Read();}catch(...){}
    if(sample_active&&performance_active){try{next.sensors=predator::read_temperatures(!next.gpu.native_temperature_answered,&performance_active);}catch(...){}}
    next.performance=true;
   }
  }catch(...){}sample=std::move(next);PostMessageW(target,sample_message,serial,0);});
 }
 void metric(unsigned i,std::optional<unsigned> n){set(metric_values[i],n?percent(static_cast<int>(*n)):L"—");SendMessageW(metric_bars[i],PBM_SETPOS,n.value_or(0),0);EnableWindow(metric_bars[i],n.has_value());}
 void apply_sample(){if(worker.joinable())worker.join();if(!shown)return;auto& s=sample;
  const bool charge_known=s.valid&&s.sys.BatteryLifePercent<=100;
  set(battery,charge_known?std::to_wstring(s.sys.BatteryLifePercent)+L" %":L"—");SendMessageW(bar,PBM_SETPOS,charge_known?s.sys.BatteryLifePercent:0,0);EnableWindow(bar,charge_known);
  set(battery_flow,s.battery.flow?(*s.battery.flow==predator::BatteryFlow::Charging?L"Cargando":*s.battery.flow==predator::BatteryFlow::Discharging?L"Descargando":L"En reposo"):L"—");
  set(battery_detail,s.source?predator::power_source_name(*s.source):s.valid&&s.sys.ACLineStatus==1?L"Conectado":s.valid&&s.sys.ACLineStatus==0?L"Batería":L"Fuente —");
  if(s.battery.rate_mw){wchar_t text[32]{};swprintf_s(text,L"%.1f W",std::abs(static_cast<double>(*s.battery.rate_mw))/1000.0);set(battery_rate,text);}else set(battery_rate,L"—");
  if(s.valid&&s.sys.BatteryLifeTime!=DWORD(-1)){auto minutes=s.sys.BatteryLifeTime/60;set(battery_time,std::to_wstring(minutes/60)+L" h "+std::to_wstring(minutes%60)+L" min restantes");}else set(battery_time,L"—");
  if(s.brightness_read){display_brightness=s.brightness;if(GetCapture()!=bright)slider(bright,display_brightness);set(bright_value,percent(display_brightness));if(s.write&&display_brightness<0)ui_status::show(parent,L"No se pudo aplicar el brillo");}
  if(expanded&&s.performance&&s.perf_tag==perf_serial){auto m=meter.Read();metric(0,m.cpu<0?std::nullopt:std::optional<unsigned>(m.cpu));metric(1,s.gpu.utilization);metric(2,m.ram<0?std::nullopt:std::optional<unsigned>(m.ram));metric(3,s.gpu.used&&s.gpu.total?gpu_telemetry::memory_percent(*s.gpu.used,*s.gpu.total):std::nullopt);
   set(temperatures[0],L"CPU: "+temp(s.sensors.cpu_c));set(temperatures[1],L"GPU: "+temp(s.gpu.temperature?std::optional<uint16_t>(static_cast<uint16_t>(*s.gpu.temperature)):s.sensors.gpu_c));set(temperatures[2],L"Sistema: "+temp(s.sensors.auxiliary_c));}
  if(pending_brightness)request();
 }
 void touch_state(unsigned state){touch_enabled=state==0?std::nullopt:std::optional<bool>(state==2);set(touchpad,state==2?L"Touchpad activo":state==1?L"Touchpad bloqueado":L"Touchpad sin confirmar");state_button(touchpad,gdi_engine::Glyph::Count,state==0?-1:state==2?1:0,state==1?dark_ui::icon_painter<dark_ui::PG::OsdTouchpadDisabled>:dark_ui::icon_painter<dark_ui::PG::OsdTouchpadEnabled>);if(touch_pending)EnableWindow(touchpad,FALSE);}
 void show(bool b){if(!panel||shown==b)return;shown=b;if(b){++perf_serial;performance_active=expanded;if(expanded)gpu_meter=std::make_shared<gpu_telemetry::Meter>();++generation;ShowWindow(panel,SW_SHOW);updating=true;try{brightness_step=preferences_store::load().brightness_step;}catch(...){}SendMessageW(bright,TBM_SETTICFREQ,brightness_step,0);SendMessageW(bright,TBM_SETLINESIZE,0,brightness_step);SendMessageW(bright,TBM_SETPAGESIZE,0,brightness_step);EnableWindow(bright,FALSE);refresh_display();audio.Open(panel,audio_message,generation);refresh_audio(true);radios.Open(panel,radio_message,generation);refresh_radios();DWORD_PTR observed=0;touch_pending=false;if(auto host=FindWindowW(predator_ipc::hotkeys_window,nullptr))SendMessageTimeoutW(host,predator_ipc::touchpad_get_message,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,150,&observed);touch_state(static_cast<unsigned>(observed));meter.Reset();updating=false;request(true);SetTimer(panel,1,expanded?2000:15000,nullptr);}
  else{sample_active=false;performance_active=false;gpu_meter.reset();KillTimer(panel,1);pending_brightness.reset();audio.Close();radios.Close();ShowWindow(panel,SW_HIDE);}}
 ~Panel(){sample_active=false;performance_active=false;if(worker.joinable())worker.join();gpu_meter.reset();audio.Close();radios.Close();Radios::Shutdown();}
 void change_step(){
  std::array<std::wstring,20> labels;std::array<gdi_engine::PopupItem,20> items{};
  for(unsigned i=0;i<20;++i){labels[i]=std::to_wstring(i+1)+L" %";items[i]={i+1,labels[i].c_str(),true,brightness_step==i+1};}
  auto n=gdi_engine::popup_menu(step,items.data(),static_cast<int>(items.size()),true);
  if(n>=1&&n<=20){brightness_step=n;preferences_store::save_brightness_step(n);SendMessageW(bright,TBM_SETLINESIZE,0,n);SendMessageW(bright,TBM_SETPAGESIZE,0,n);}
 }
 void command(int id,int code){if(updating||!shown)return;
  if(code==BN_CLICKED){if(id==wifi_id||id==bt_id){radios.Toggle(id==bt_id);refresh_radios();}else if(id==mic_id){auto v=audio.Read();if(v.mic>=0&&FAILED(audio.Mic(v.mic==0)))ui_status::show(parent,L"No se pudo cambiar el micrófono");refresh_audio(false);}
   else if(id==touch_id){if(!touch_enabled||touch_pending)return;DWORD_PTR accepted=0;auto host=FindWindowW(predator_ipc::hotkeys_window,nullptr);if(host&&SendMessageTimeoutW(host,predator_ipc::touchpad_set_message,*touch_enabled?1:2,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,200,&accepted)&&accepted){touch_pending=true;EnableWindow(touchpad,FALSE);}else ui_status::show(parent,L"No se pudo solicitar el touchpad al residente");}
   else if(id==step_id)change_step();
   else if(id==drr_id){if(dynamic_refresh.can_change){updating=true;display_busy=true;auto rc=SystemActions::SetDynamicRefresh(display_name.c_str(),!dynamic_refresh.enabled);display_busy=false;refresh_display();if(rc!=ERROR_SUCCESS)ui_status::show(parent,L"Frecuencia dinámica no disponible");}}
   else if(id==mute_id){if(FAILED(audio.Mute(!audio.Read().muted)))ui_status::show(parent,L"No se pudo cambiar el audio");refresh_audio(false);}
   else if(id==performance_id){expanded=!expanded;++perf_serial;performance_active=expanded;if(expanded){gpu_meter=std::make_shared<gpu_telemetry::Meter>();for(unsigned i=0;i<4;++i)metric(i,{});for(auto t:temperatures)set(t,L"—");}else gpu_meter.reset();meter.Reset();layout();KillTimer(panel,1);SetTimer(panel,1,expanded?2000:15000,nullptr);if(expanded)request();}
  }
  if(code==CBN_SELCHANGE){int index=-1;
   if(id==project_id){display_busy=true;if(SystemActions::SetProjection(selected(projection))!=ERROR_SUCCESS)ui_status::show(parent,L"Proyección no disponible");display_busy=false;refresh_display();}
   else if(id==hz_id){index=selected(frequency);if(index>=0&&static_cast<size_t>(index)<rates.size()){DEVMODEW mode{};mode.dmSize=sizeof(mode);if(EnumDisplaySettingsW(display_name.c_str(),ENUM_CURRENT_SETTINGS,&mode)){mode.dmFields=DM_DISPLAYFREQUENCY;mode.dmDisplayFrequency=rates[index];display_busy=true;if(ChangeDisplaySettingsExW(display_name.c_str(),&mode,nullptr,CDS_TEST,nullptr)!=DISP_CHANGE_SUCCESSFUL||ChangeDisplaySettingsExW(display_name.c_str(),&mode,nullptr,CDS_UPDATEREGISTRY,nullptr)!=DISP_CHANGE_SUCCESSFUL)ui_status::show(parent,L"Frecuencia no disponible");display_busy=false;}refresh_display();}}
   else if(id==output_id||id==input_id){auto hr=id==output_id?audio.Select(selected(output)):audio.SelectInput(selected(input));if(FAILED(hr))ui_status::show(parent,L"No se pudo seleccionar el dispositivo");refresh_audio(true);}
  }
 }
 void scroll(HWND h,int code){if(!shown||updating)return;int value=static_cast<int>(SendMessageW(h,TBM_GETPOS,0,0));if(h==volume){set(volume_value,percent(value));if(FAILED(audio.Volume(value)))refresh_audio(false);}else if(h==bright){set(bright_value,percent(value));if(code!=TB_THUMBTRACK){pending_brightness=static_cast<unsigned>(value);request();}}}
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}auto self=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(!self)return DefWindowProcW(h,m,w,l);try{switch(m){
 case WM_ERASEBKGND:return dark_ui::erase(h,w);
 case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);auto p=[&](int n){return self->px(n);};auto theme=gdi_engine::theme_for_window(h);
  auto rect=[&](int a,int b,int c,int d){return RECT{p(a),p(b),p(c),p(d)};};
  for(RECT r:{rect(16,0,602,100),rect(16,108,305,292),rect(313,108,602,292),rect(16,300,602,self->height()-6)})dark_ui::rounded(dc,r,p(8),theme.surface,theme.border);
  auto glyph=[&](int x,int y,gdi_engine::Glyph g,COLORREF color=CLR_INVALID){gdi_engine::draw(dc,p(x),p(y),p(16),g,color==CLR_INVALID?theme.text:color,theme.surface);};
  auto pred=[&](int x,int y,dark_ui::PG g,COLORREF color=CLR_INVALID){gdi_engine::draw_predator(dc,p(x),p(y),p(16),g,color==CLR_INVALID?theme.text:color,theme.surface);};
  const auto green=dark_ui::dark_mode?RGB(101,199,124):RGB(42,144,76);
  pred(48,31,dark_ui::PG::ExtraBatteryLevel,green);pred(34,82,dark_ui::PG::ActionBattery,theme.muted);
  pred(37,126,dark_ui::PG::ModuleLighting);pred(37,175,dark_ui::PG::ModuleLighting,theme.muted);pred(282,175,dark_ui::PG::ModuleLighting);
  sound_icon(dc,rect(327,118,343,134),theme.text,theme.surface);glyph(37,216,gdi_engine::Glyph::System);glyph(335,216,gdi_engine::Glyph::System);pred(335,261,dark_ui::PG::OsdMicActive);
  if(self->expanded){
   pred(38,352,dark_ui::PG::PowerCpu);pred(324,352,dark_ui::PG::PowerGpu);glyph(38,400,gdi_engine::Glyph::Memory);glyph(324,400,gdi_engine::Glyph::Memory);
   auto text=[&](const wchar_t* str,RECT r){gdi_engine::DrawContext(dc,self->dpi,theme).text(r,str,self->font,theme.text,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);};
   text(L"CPU",rect(53,342,150,364));text(L"GPU",rect(339,342,438,364));text(L"RAM",rect(53,390,150,412));text(L"VRAM",rect(339,390,438,412));
   gdi_engine::fill(dc,rect(29,440,588,441),theme.border);
   glyph(39,460,gdi_engine::Glyph::Temperature,RGB(190,110,61));glyph(230,460,gdi_engine::Glyph::Temperature,RGB(65,126,176));glyph(419,460,gdi_engine::Glyph::Temperature,RGB(62,151,126));
  }EndPaint(h,&ps);return 0;}
 case WM_CTLCOLORSTATIC:{auto result=dark_ui::colors(m,w,l);auto child=reinterpret_cast<HWND>(l);auto dc=reinterpret_cast<HDC>(w);auto theme=gdi_engine::theme_for_window(h);COLORREF temp_color[]={RGB(181,104,47),RGB(57,120,176),RGB(56,138,112)};COLORREF temp_dark[]={RGB(216,160,120),RGB(138,194,231),RGB(119,195,169)};
  for(unsigned i=0;i<3;++i)if(child==self->temperatures[i])SetTextColor(dc,dark_ui::dark_mode?temp_dark[i]:temp_color[i]);
  if(child==self->battery_flow||child==self->battery_detail||child==self->battery_rate||child==self->battery_time)SetTextColor(dc,theme.muted);
  SetBkColor(dc,theme.surface);SetBkMode(dc,TRANSPARENT);static HBRUSH light=CreateSolidBrush(gdi_engine::window_theme(false).surface),dark=CreateSolidBrush(gdi_engine::window_theme(true).surface);(void)result;return reinterpret_cast<LRESULT>(dark_ui::dark_mode?dark:light);}
 case WM_CTLCOLORBTN:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:return dark_ui::colors(m,w,l);
 case WM_COMMAND:self->command(LOWORD(w),HIWORD(w));return 0;
 case WM_HSCROLL:self->scroll(reinterpret_cast<HWND>(l),LOWORD(w));return 0;
 case WM_TIMER:if(w==1){self->request();if(!FindWindowW(predator_ipc::hotkeys_window,nullptr)){self->refresh_audio(false);self->touch_pending=false;self->touch_state(0);}}return 0;
 case audio_message:if(self->shown&&w==self->generation){if(l)self->audio.RefreshDevices();self->refresh_audio(l!=0);}return 0;
 case radio_message:if(self->shown&&w==self->generation){self->refresh_radios();if(FAILED(self->radios.Error()))ui_status::show(self->parent,L"Radio no disponible");}return 0;
 
 case sample_message:if(w==self->generation&&self->shown)self->apply_sample();else {if(self->worker.joinable())self->worker.join();if(self->shown)self->request(true);}return 0;
 }}catch(...){ui_status::show(self->parent,L"Control no disponible");return 0;}return DefWindowProcW(h,m,w,l);}
};
}
