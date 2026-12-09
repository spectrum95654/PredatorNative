#include "predator/wmi.hpp"
#include "predator/lighting.hpp"
#include "predator/platform.hpp"
#include "predator/profiles.hpp"
#include "predator/buttons.hpp"
#include "predator/fans.hpp"
#include "predator/sensors.hpp"
#include "predator/mux.hpp"
#include "predator/battery.hpp"
#include "predator/usb.hpp"
#include "predator/display.hpp"
#include "predator/keyboard.hpp"
#include "predator/telemetry.hpp"
#include "predator/graphics.hpp"
#include "predator/power.hpp"
#include "predator/osd.hpp"
#include "predator/osd_events.hpp"
#include "predator/controller.hpp"
#include "predator/activation.hpp"
#include "predator/resources.hpp"
#include "predator/runtime.hpp"
#include <iostream>
#include <string>
#include <stdexcept>
using namespace predator;
template<class T>void print(const wchar_t* label,const std::optional<T>& v){std::wcout<<label<<L": ";if(v)std::wcout<<*v;else std::wcout<<L"N/D";std::wcout<<L'\n';}
void help(){std::wcout<<L"PredatorNative 0.4.2 - diagnostic only\n  model | profile | profile-available | profile-info | memory-info | fans | sensors [--gpu|--aux] | cpu | graphics | mux | battery | usb | overdrive | keyboard | button | button-cycle --confirm [asset folder] | button-predator-test | power | osd-state | osd <0..12> <asset folder>\n  profile-set <0..4> --confirm | fans-set <auto|max|cpu-max|gpu-max> --confirm\n  led-info | led-static <keyboard|button|lid> <mask decimal> <brightness> <R> <G> <B> --confirm\n  mux-set <1|2|3> --confirm | battery-set <80|100> --confirm\n  usb-set <0|1> <10|20|30> --confirm | overdrive-set <0|1> --confirm\n  keyboard-timeout <0|30> --confirm | fans-manual <cpu|gpu|both> <CPU%> <GPU%> --confirm\n  memory-inventory | battery-health | graphics-overview [--gpu] | assets-check <folder> | graphics-assets-check <imported root> | event-test | activation-test\nNo services are stopped. All writes require Acer isolation and explicit confirmation.\n  led-effect <keyboard|button|lid> <mask> <firmware mode> <brightness> <speed> <direction> <R> <G> <B> --confirm\n  event-monitor <asset folder> [--confirm] (optional profile writes; close window to exit).\n";}
unsigned number(const wchar_t* arg,unsigned max){std::wstring s(arg);if(s.empty()||s.size()>3||s.find_first_not_of(L"0123456789")!=std::wstring::npos)throw std::invalid_argument("Decimal number required");auto n=std::stoul(s);if(n>max)throw std::invalid_argument("Number out of range");return static_cast<unsigned>(n);}
namespace {
LRESULT CALLBACK diag_event_proc(HWND h,UINT m,WPARAM w,LPARAM l){
 auto* runtime=reinterpret_cast<Runtime*>(GetWindowLongPtrW(h,GWLP_USERDATA));
 if(m==WM_CLOSE){PostQuitMessage(0);return 0;}
 if(runtime){try{if(runtime->process(m,w,l))return 0;}catch(const std::exception& e){std::cerr<<"Event error: "<<e.what()<<'\n';}}
 return DefWindowProcW(h,m,w,l);
}
void monitor_events(const std::filesystem::path& assets,bool profiles){
 require_supported_machine();require_isolated();if(!missing_osd_assets(assets).empty())throw std::runtime_error("Original OSD assets missing; run assets-check");
 WNDCLASSW cls{};cls.lpfnWndProc=diag_event_proc;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"PredatorNativeDiagnosticEvents";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
 if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Diagnostic window class failed");
 HWND h=CreateWindowExW(0,cls.lpszClassName,L"PredatorNative diagnostic - press keys; close to exit",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,520,160,nullptr,nullptr,cls.hInstance,nullptr);
 if(!h)throw std::runtime_error("Diagnostic window failed");
 try{Osd osd;RuntimeOptions options;options.profile_button=profiles;Runtime runtime(h,WM_APP+100,{[&](OsdState state){std::wcout<<L"OSD: "<<osd_filename(state)<<L'\n';osd.show(state,assets);},[]{std::wcout<<L"PHYSICAL Predator activation event\n";},[](SessionChange){std::wcout<<L"Session event\n";}},{},options,[](const char* e){std::cerr<<e<<'\n';});
 SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&runtime));ShowWindow(h,SW_SHOW);UpdateWindow(h);std::wcout<<L"Focus the diagnostic window for lock-key state. Close it to stop. Profile writes: "<<profiles<<L'\n';MSG msg{};BOOL r;while((r=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}SetWindowLongPtrW(h,GWLP_USERDATA,0);if(r<0)throw std::runtime_error("Message loop failed");
 }catch(...){SetWindowLongPtrW(h,GWLP_USERDATA,0);DestroyWindow(h);throw;}DestroyWindow(h);
}
}
int wmain(int argc,wchar_t** argv){try{if(argc<2){help();return 0;}std::wstring cmd=argv[1];if(cmd==L"--help"){help();return 0;}if(cmd==L"profile-info"&&argc==2){std::wcout<<L"Historical reference PHN16-73 V1.28 / AC / AUTO / idle. HWiNFO CPU, nvidia-smi GPU; not live.\n";for(auto& r:profile_references){std::wcout<<profile_name(r.profile)<<L" PL1 static/dynamic "<<r.pl1_static_w<<L"/"<<r.pl1_dynamic_w<<L" W PL2 static/dynamic "<<r.pl2_static_w<<L"/"<<r.pl2_dynamic_w<<L" W GPU current limit samples: ";for(unsigned i=0;i<r.gpu_sample_count;++i)std::wcout<<r.gpu_current_limit_w[i]<<L" W ";std::wcout<<L'\n';}return 0;}
 if(cmd==L"memory-info"&&argc==2){std::wcout<<L"HWiNFO V5 historical reference, not live: "<<reference_dimm_count<<L" x "<<reference_dimm_gib<<L" GiB "<<reference_dimm_model<<L'\n';for(auto& r:memory_states)std::wcout<<r.nominal_mt_s<<L" MT/s clock "<<r.min_mhz<<L"-"<<r.max_mhz<<L" MHz Gear "<<r.gear<<L" CL-tRCD-tRP-tRAS "<<r.tcl<<L"-"<<r.trcd<<L"-"<<r.trp<<L"-"<<r.tras<<L'\n';return 0;}
 if(cmd==L"button-predator-test"&&argc==2){ButtonCallbacks c;c.open_application=[](){std::wcout<<L"SIMULATED Predator launch callback (no physical detection, no application launched)\n";};return dispatch_predator_activation(c)==ButtonResult::PredatorRequested?0:1;}
 if(cmd==L"assets-check"&&argc==3){auto missing=missing_osd_assets(argv[2]);for(const auto& f:missing)std::wcout<<L"Missing: "<<f.wstring()<<L'\n';std::wcout<<L"Missing "<<missing.size()<<L" / 91\n";return missing.empty()?0:1;}
 if(cmd==L"event-test"&&argc==2){Controller c({}, {[](OsdState s){std::wcout<<L"SIMULATED OSD: "<<osd_filename(s)<<L'\n';},[]{std::wcout<<L"SIMULATED activation\n";},[](SessionChange){std::wcout<<L"SIMULATED session\n";}});EventDispatcher e([&](const Event& v){c.handle(v);});for(auto p:{Profile::Turbo,Profile::Performance,Profile::Balanced,Profile::Quiet,Profile::Eco})e.publish(ProfileChanged{p});for(bool b:{false,true}){e.publish(CapsChanged{b});e.publish(NumChanged{b});e.publish(MicChanged{b});e.publish(TouchpadChanged{b});}e.publish(PredatorRequested{});e.publish(SessionChanged{SessionChange::Resume});return 0;}
 if(cmd==L"activation-test"&&argc==2){Activation a;if(a.primary()){std::wcout<<L"Primary IPC instance. Run activation-test in another console within 30 s. No hardware detection.\n";auto r=WaitForSingleObject(a.wait_handle(),30000);std::wcout<<(r==WAIT_OBJECT_0?L"Activation received":L"No activation")<<L'\n';return r==WAIT_OBJECT_0?0:1;}a.request();std::wcout<<L"Activation requested\n";return 0;}
 ComSession com;
 if(cmd==L"model"&&argc==2){require_supported_machine();std::wcout<<L"PHN16-73 / BIOS V1.28 OK\n";}
 else if(cmd==L"power"&&argc==2){auto p=read_power();std::wcout<<power_source_name(p.source)<<L" | HID raw 0x"<<std::hex<<unsigned(p.raw)<<std::dec<<L" | Windows AC "<<unsigned(p.windows_ac)<<L" | battery "<<unsigned(p.battery_percent)<<L"%\n";}
 else if(cmd==L"osd-state"&&argc==2){auto k=lock_keys_for_current_thread();std::wcout<<L"Caps (thread) "<<k.caps<<L" Num (thread) "<<k.num<<L" Mic muted "<<default_microphone_muted()<<L"\n";print(L"Touchpad registry reference only",touchpad_registry_reference());}
 else if(cmd==L"osd"&&argc==4){Osd osd;osd.show(static_cast<OsdState>(number(argv[2],12)),argv[3]);while(osd.visible()){if(MsgWaitForMultipleObjects(0,nullptr,FALSE,INFINITE,QS_ALLINPUT)==WAIT_FAILED)throw std::runtime_error("OSD message wait failed");MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){osd.hide();break;}TranslateMessage(&m);DispatchMessageW(&m);}}}
 else if(cmd==L"profile"&&argc==2){std::wcout<<profile_name(get_profile())<<L'\n';}
 else if(cmd==L"fans"&&argc==2){auto f=read_fans();std::wcout<<L"Behavior: 0x"<<std::hex<<f.behavior<<std::dec<<L" CPU setting: "<<f.cpu_percent<<L" GPU setting: "<<f.gpu_percent<<L'\n';}
 else if(cmd==L"profile-available"&&argc==2){auto p=read_power();for(unsigned i=0;i<5;++i){auto mode=static_cast<Profile>(i);std::wcout<<profile_name(mode)<<L" available="<<profile_available(mode,p.raw,p.windows_ac)<<L" write_allowed="<<profile_write_allowed(mode,p.raw,p.windows_ac,p.battery_percent)<<L'\n';}}
 else if(cmd==L"graphics-assets-check"&&argc==3){auto missing=missing_graphic_assets(argv[2]);for(auto& x:missing)std::wcout<<x.wstring()<<L'\n';std::wcout<<L"Missing graphic assets: "<<missing.size()<<L" / 33\n";return missing.empty()?0:2;}
 else if(cmd==L"sensors"&&(argc==2||(argc==3&&(std::wstring(argv[2])==L"--gpu"||std::wstring(argv[2])==L"--aux")))){auto s=read_sensors(argc==3&&std::wstring(argv[2])==L"--gpu",argc==3&&std::wstring(argv[2])==L"--aux");if(argc==3&&std::wstring(argv[2])==L"--aux")print(L"Auxiliary 0301 C (unclassified)",s.auxiliary_c);print(L"CPU C",s.cpu_c);print(L"GPU C",s.gpu_c);print(L"CPU RPM",s.cpu_rpm);print(L"GPU RPM",s.gpu_rpm);}
 else if(cmd==L"memory-inventory"&&argc==2){for(auto& m:memory_inventory()){std::wcout<<m.locator<<L" | "<<m.manufacturer<<L" | "<<m.part<<L" | bytes "<<m.capacity<<L'\n';print(L"Configured MT/s (SMBIOS, not live)",m.configured_mt_s);print(L"Configured voltage mV",m.voltage_mv);}}
 else if(cmd==L"battery-health"&&argc==2){auto h=read_battery_health();print(L"Designed mWh",h.designed_mwh);print(L"Full charged capacity mWh",h.full_mwh);print(L"Health estimate %",h.health_percent);}
 else if(cmd==L"graphics-overview"&&(argc==2||(argc==3&&std::wstring(argv[2])==L"--gpu"))){std::wcout<<L"May affect GPU power state; no D3cold conclusion\n";auto o=graphics_overview(argc==3);for(auto& g:o.adapters){std::wcout<<g.adapter.name<<L" | "<<g.adapter.luid<<L'\n';print(L"Busiest engine %",g.busiest_percent);print(L"GPU temperature C",g.temperature_c);for(auto& m:g.memory)std::wcout<<L"phys "<<m.phys<<L" dedicated "<<m.dedicated<<L" shared "<<m.shared<<L" committed "<<m.committed<<L'\n';}std::wcout<<L"Unmatched/raw adapters retained: "<<o.raw.activity.size()<<L" activity rows, rejected "<<o.raw.rejected<<L'\n';}
 else if(cmd==L"cpu"&&argc==2){auto m=memory();std::wcout<<L"RAM total bytes: "<<m.total<<L" available: "<<m.available<<L'\n';CpuCounters c;for(int i=0;i<5;++i){Sleep(1000);auto s=c.sample();print(L"CPU time %",s.time);print(L"CPU utility %",s.utility);print(L"CPU performance %",s.performance);print(L"Frequency reported MHz",s.frequency);}}
 else if(cmd==L"graphics"&&argc==2){std::wcout<<L"GPU queries may affect power state; not a D3cold test.\n";for(auto& a:adapters())std::wcout<<a.luid<<L" | "<<a.name<<L" | vendor 0x"<<std::hex<<a.vendor<<std::dec<<L" | dedicated capacity "<<a.dedicated_capacity<<L" | flags "<<a.flags<<L'\n';auto s=graphics_sample();std::wcout<<L"Parsed "<<s.parsed<<L" rejected "<<s.rejected<<L" untyped "<<s.untyped<<L'\n';for(auto& a:s.activity)std::wcout<<a.luid<<L" busiest "<<a.busiest<<L"% phys="<<a.phys<<L" engine="<<a.engine<<L" "<<a.kind<<(a.busiest>100?L" INVALID >100%":L"")<<L'\n';for(auto& m:s.memory)std::wcout<<m.luid<<L" phys="<<m.phys<<L" dedicated="<<m.dedicated<<L" shared="<<m.shared<<L" committed="<<m.committed<<L'\n';}
 else if(cmd==L"mux"&&argc==2){auto v=read_mux();std::wcout<<L"Configured MUX: "<<static_cast<unsigned>(v.configured)<<L" capabilities "<<v.capabilities<<L'\n';}
 else if(cmd==L"battery"&&argc==2){auto v=read_battery_limit();std::wcout<<L"Charge limit: "<<(v.limited()?80:100)<<L"%\n";}
 else if(cmd==L"usb"&&argc==2){auto v=read_usb_charge();std::wcout<<L"USB off charging: "<<v.enabled<<L" cutoff "<<v.cutoff<<L"%\n";}
 else if(cmd==L"overdrive"&&argc==2){std::wcout<<L"LCD overdrive: "<<read_overdrive()<<L'\n';}
 else if(cmd==L"keyboard"&&argc==2){auto v=read_keyboard();std::wcout<<L"State "<<v.state<<L" brightness "<<v.brightness<<L" timeout "<<v.timeout<<L" s\n";}
 else if(cmd==L"mux-set"&&argc==4&&std::wstring(argv[3])==L"--confirm"){set_mux(static_cast<MuxMode>(number(argv[2],3)));std::wcout<<L"Readback OK. Reboot manually if required.\n";}
 else if(cmd==L"battery-set"&&argc==4&&std::wstring(argv[3])==L"--confirm"){auto v=number(argv[2],100);if(v!=80&&v!=100)throw std::invalid_argument("80 or 100 required");set_battery_limit(v==80);std::wcout<<L"Readback OK\n";}
 else if(cmd==L"usb-set"&&argc==5&&std::wstring(argv[4])==L"--confirm"){set_usb_charge({number(argv[2],1)==1,number(argv[3],30)});std::wcout<<L"Readback OK\n";}
 else if(cmd==L"overdrive-set"&&argc==4&&std::wstring(argv[3])==L"--confirm"){set_overdrive(number(argv[2],1)==1);std::wcout<<L"Readback OK\n";}
 else if(cmd==L"keyboard-timeout"&&argc==4&&std::wstring(argv[3])==L"--confirm"){set_keyboard_timeout(number(argv[2],30));std::wcout<<L"Readback OK\n";}
 else if(cmd==L"fans-manual"&&argc==6&&std::wstring(argv[5])==L"--confirm"){std::wstring f=argv[2];ManualFan m;if(f==L"cpu")m=ManualFan::Cpu;else if(f==L"gpu")m=ManualFan::Gpu;else if(f==L"both")m=ManualFan::Both;else throw std::invalid_argument("Fan channel");set_manual_fans(m,number(argv[3],100),number(argv[4],100));std::wcout<<L"Readback OK; restore AUTO when done\n";}
 else if(cmd==L"button"&&argc==2){std::wcout<<L"Press profile button (30 seconds). This only listens.\n";std::wcout<<(wait_profile_button(30000)?L"04 85 FF received":L"No matching event")<<L'\n';}
 else if(cmd==L"button-cycle"&&(argc==3||argc==4)&&std::wstring(argv[2])==L"--confirm"){
  require_supported_machine();require_isolated();auto p=read_power();
  if(!profile_available(Profile::Balanced,p.raw,p.windows_ac))throw std::runtime_error("Unrecognized or inconsistent power source");
  Osd osd;ButtonCallbacks callbacks;
  callbacks.profile_changed=[&](ProfileTransition t,OsdState state){std::wcout<<profile_name(t.before)<<L" -> "<<profile_name(t.after)<<L" | verified | OSD "<<osd_filename(state)<<L'\n';if(argc==4)osd.show(state,argv[3]);};
  ProfileButtonListener listener;
  std::wcout<<L"Press the physical profile button once (30 seconds). This changes the profile and leaves the confirmed result active.\n";
  auto result=listener.wait_and_dispatch(30000,callbacks);
  if(result!=ButtonResult::ProfileChanged){std::wcout<<L"No profile write confirmed (timeout or blocked power).\n";return 2;}
  while(osd.visible()){if(MsgWaitForMultipleObjects(0,nullptr,FALSE,INFINITE,QS_ALLINPUT)==WAIT_FAILED)throw std::runtime_error("OSD message wait failed");MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){osd.hide();break;}TranslateMessage(&m);DispatchMessageW(&m);}}
 }
 else if(cmd==L"profile-set"&&argc==4&&std::wstring(argv[3])==L"--confirm"){std::wstring p=argv[2];if(p.size()!=1||p[0]<L'0'||p[0]>L'4')throw std::invalid_argument("Profile 0..4 required");set_profile(static_cast<Profile>(p[0]-L'0'));std::wcout<<L"Readback OK\n";}
 else if(cmd==L"fans-set"&&argc==4&&std::wstring(argv[3])==L"--confirm"){std::wstring p=argv[2];FanMode mode;if(p==L"auto")mode=FanMode::Auto;else if(p==L"max")mode=FanMode::MaxBoth;else if(p==L"cpu-max")mode=FanMode::MaxCpu;else if(p==L"gpu-max")mode=FanMode::MaxGpu;else throw std::invalid_argument("Unknown fan mode");set_fans(mode);std::wcout<<L"Readback OK\n";}
 else if(cmd==L"led-info"&&argc==2){for(auto c:lighting_capabilities())std::wcout<<L"Target 0x"<<std::hex<<static_cast<unsigned>(c.target)<<L" modes 0x"<<c.modes<<std::dec<<L" zones "<<c.zones<<L'\n';}
 else if(cmd==L"event-monitor"&&(argc==3||(argc==4&&std::wstring(argv[3])==L"--confirm"))){monitor_events(argv[2],argc==4);}
 else if(cmd==L"led-effect"&&argc==12&&std::wstring(argv[11])==L"--confirm"){std::wstring p=argv[2];LedTarget t;if(p==L"keyboard")t=LedTarget::Keyboard;else if(p==L"button")t=LedTarget::Button;else if(p==L"lid")t=LedTarget::Lid;else throw std::invalid_argument("Invalid LED target");LedSettings v{t,number(argv[3],15),static_cast<LedEffect>(number(argv[4],11)),number(argv[5],100),number(argv[6],9),number(argv[7],1),{static_cast<uint8_t>(number(argv[8],255)),static_cast<uint8_t>(number(argv[9],255)),static_cast<uint8_t>(number(argv[10],255))}};set_light(v);std::wcout<<L"Feature report sent; verify effect visually.\n";}
 else if(cmd==L"led-static"&&argc==9&&std::wstring(argv[8])==L"--confirm"){std::wstring p=argv[2];LedTarget t;if(p==L"keyboard")t=LedTarget::Keyboard;else if(p==L"button")t=LedTarget::Button;else if(p==L"lid")t=LedTarget::Lid;else throw std::invalid_argument("Invalid LED target");auto mask=number(argv[3],15),b=number(argv[4],100);LedColor c{static_cast<uint8_t>(number(argv[5],255)),static_cast<uint8_t>(number(argv[6],255)),static_cast<uint8_t>(number(argv[7],255))};set_static_light(t,mask,b,c);std::wcout<<L"Feature report sent; verify color visually. No readback of current RGB.\n";}
 else {help();return 2;}return 0;}catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<'\n';return 1;}}
