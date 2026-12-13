#include "hotkeys_model.hpp"
#include "profile_geometry.hpp"
#include <initializer_list>
#include <vector>
#include "../apps/common/color_picker_model.hpp"
#include "cpu_power_model.hpp"
#include "settings_model.hpp"
#include "cooling_model.hpp"
#include "predator/battery.hpp"
#include "predator/sensors.hpp"
#include <cmath>
#include <stdexcept>
#include <iostream>
using namespace predator;
using namespace predator::settings;
void check_at(bool ok,int line){if(!ok)throw std::runtime_error("settings test failed at "+std::to_string(line));}
#define check(...) check_at((__VA_ARGS__),__LINE__)
template<class F> void reject(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("invalid setting accepted");}
struct MockCanvas {struct Point{int x,y;};std::vector<int> trace;
 void point(int x,int y){check(x>=0&&x<=48&&y>=0&&y<=48);trace.push_back(x);trace.push_back(y);}
 void line(int x,int y,int a,int b){trace.push_back(1);point(x,y);point(a,b);}
 void path(std::initializer_list<Point> p){check(p.size()>1);trace.push_back(2);trace.push_back(static_cast<int>(p.size()));for(auto q:p)point(q.x,q.y);}
 void curve(int x,int y,std::initializer_list<Point> p){check(p.size()>0&&p.size()%3==0);trace.push_back(3);point(x,y);trace.push_back(static_cast<int>(p.size()));for(auto q:p)point(q.x,q.y);}
 void circle(int x,int y,int r){check(r>0);trace.push_back(4);point(x,y);trace.push_back(r);}
 void rounded(int l,int t,int r,int b,int rad){check(l<r&&t<b&&rad>0);trace.push_back(5);point(l,t);point(r,b);trace.push_back(rad);}
};
int main(){
 std::array<MockCanvas,13> icons;
 for(int i=0;i<13;++i){auto& c=icons[i];predator_icons::osd(c,i);check(!c.trace.empty());if(i<5){MockCanvas p;predator_icons::profile(p,4-i);check(p.trace==c.trace);}}
 for(unsigned i=0;i<icons.size();++i)for(unsigned j=0;j<i;++j)check(icons[i].trace!=icons[j].trace);
 check(layout::anchored_edge(0,1920,520)==1388);
 check(layout::anchored_edge(0,1040,600)==428);
 check(layout::anchored_edge(-1920,0,520)==-532);
 check(layout::anchored_edge(0,530,520)==10);
 check(layout::anchored_edge(0,400,520)==0);
 check(layout::width==618);check(layout::prefs_body_end(true)==99);
 // Actual captured function flags and status; no command generation in simulation.
 check(battery_calibration_status({3,{1,0,0,0,0}})==CalibrationStatus::Inactive);
 check(battery_calibration_status({3,{1,1,0,0,0}})==CalibrationStatus::Active);
 check(battery_calibration_status({1,{1,0,0,0,0}})==CalibrationStatus::Unsupported);
 check(battery_calibration_status({3,{1,255,0,0,0}})==CalibrationStatus::Unknown);
 check(calibration_start_allowed({3,{0,0,0,0,0}},true,50));
 check(calibration_start_allowed({3,{1,0,0,0,0}},true,90));
 check(!calibration_start_allowed({3,{0,1,0,0,0}},true,90));
 check(calibration_start_allowed({3,{0,0,0,0,0}},false,90));
 check(calibration_start_allowed({3,{0,0,0,0,0}},true,49));
 check(calibration_start_allowed({3,{0,0,0,0,0}},true,255));
 check(!calibration_start_allowed({1,{0,0,0,0,0}},true,90));
 check(!calibration_start_allowed({3,{0,255,0,0,0}},true,90));
 check(calibration_cancel_allowed({3,{0,1,0,0,0}}));
 check(!calibration_cancel_allowed({3,{0,0,0,0,0}}));
 check(layout::calibration_buttons_y+28+layout::margin==layout::expanded_panel_height);

 // Color picker model: exact 8-bit RGB round trip, input and spectrum edges.
 namespace cp=color_picker::model;
 for(unsigned r=0;r<=255;r+=17)for(unsigned g=0;g<=255;g+=17)for(unsigned b=0;b<=255;b+=17){
  const auto c=cp::unpack((r<<16)|(g<<8)|b);check(cp::pixel(cp::rgb(cp::hsv(c)))==cp::pixel(c));
 }
 check(cp::pixel(cp::rgb({360,1,1}))==0xff0000);check(cp::pixel(cp::rgb({-120,1,1}))==0x0000ff);
 check(cp::hsv({128,128,128},217).h==217);check(cp::hsv({0,0,0},90).h==90);
 check(cp::hex(L"#8000ff")&&cp::pixel(*cp::hex(L"#8000ff"))==0x8000ff);
 check(cp::hex(L"000000")&&cp::hex(L"FFFFFF"));check(!cp::hex(L"12345")&&!cp::hex(L"XYZXYZ")&&!cp::hex(L"##000000"));
 check(cp::component(L"0")==0&&cp::component(L"255")==255&&!cp::component(L"256")&&!cp::component(L"-1")&&!cp::component(L""));
 check(cp::spectrum_pixel({255,0,0},0,0,320,180)==0xffffff);
 check(cp::spectrum_pixel({255,0,0},319,0,320,180)==0xff0000);
 check(cp::spectrum_pixel({255,0,0},319,179,320,180)==0);
 using predator::Profile;
 // The displayed references are exact measured CA limits, not actual power draw.
 const wchar_t* cpu_text[]={L"CPU: PL1 130 W · PL2 160 W",L"CPU: PL1 105 W · PL2 160 W",L"CPU: PL1 80 W · PL2 160 W",L"CPU: PL1 55 W · PL2 160 W",L"CPU: PL1 45 W · PL2 50 W"};
 const wchar_t* gpu_text[]={L"GPU: 140 W",L"GPU: 130 W",L"GPU: 106,49–107,81 W",L"GPU: 93,61–97,73 W",L"GPU: 90 W"};
 for(unsigned i=0;i<5;++i){auto t=hotkeys_model::power_reference_text(static_cast<Profile>(i));check(std::wcscmp(t.cpu.data(),cpu_text[i])==0);check(std::wcscmp(t.gpu.data(),gpu_text[i])==0);}
 const auto unknown=hotkeys_model::power_reference_text(static_cast<Profile>(255));check(unknown.cpu[0]==0&&unknown.gpu[0]==0);
 // Exhaustive source decoding: only corroborated AC grants unrestricted profiles.
 for(unsigned h=0;h<=255;++h)for(unsigned w=0;w<=255;++w){
  auto source=confirmed_power_source(static_cast<uint8_t>(h),static_cast<uint8_t>(w));std::optional<PowerSource> expected;
  if(w==0&&(h==0||h==1||h==4))expected=PowerSource::Battery;else if(w==1&&h==1)expected=PowerSource::AC;else if(w==1&&(h==0||h==4))expected=PowerSource::UsbPd;
  check(source==expected);if(!source)continue;auto card=hotkeys_model::power_card_text(Profile::Balanced,*source);check(card.has_ac_reference==(*source==PowerSource::AC));check(card.source&&*card.source);
  if(card.has_ac_reference){check(std::wcscmp(card.reference.cpu.data(),cpu_text[2])==0);check(std::wcscmp(card.reference.gpu.data(),gpu_text[2])==0);}
  else if(*source==PowerSource::Battery){check(std::wcscmp(card.reference.cpu.data(),cpu_text[2])==0);check(!card.reference.gpu[0]);}else check(!card.reference.cpu[0]&&!card.reference.gpu[0]);
 }
 check(std::wcscmp(hotkeys_model::power_card_text(Profile::Balanced,PowerSource::UsbPd).source,L"USB-C PD")==0);
 check(std::wcscmp(hotkeys_model::power_card_text(Profile::Balanced,PowerSource::Battery).source,L"Batería")==0);
 check(std::wcscmp(hotkeys_model::power_card_text(Profile::Balanced,PowerSource::AC).source,L"Cargador CA")==0);
 check(!hotkeys_model::power_card_text(static_cast<Profile>(255),PowerSource::AC).has_ac_reference);
 check(hotkeys_model::decode("profiles=31\n").eco_threshold==60);check(hotkeys_model::decode(hotkeys_model::encode({31,73})).eco_threshold==73);reject([&]{hotkeys_model::decode("profiles=31\neco_threshold=101\n");});
 // Hotkeys backups reuse the exact parser of the resident configuration.
 {hotkeys_model::Preferences hp{7};auto data=hotkeys_model::encode(hp);auto parsed=hotkeys_model::decode(data);check(parsed.profiles==hp.profiles);check(hotkeys_model::encode(parsed)==data);reject([&]{hotkeys_model::decode(data+"tray=1\n");});reject([&]{hotkeys_model::decode("profiles=0\n");});reject([&]{hotkeys_model::decode("profiles=32\n");});reject([&]{hotkeys_model::decode("version=1\n");});reject([&]{hotkeys_model::decode(std::string(513,'x'));});}
 check(hotkeys_model::layout::card_height==96&&hotkeys_model::layout::card_extra==33);
 auto battery_eco=hotkeys_model::power_card_text(Profile::Eco,PowerSource::Battery);
 check(std::wcscmp(battery_eco.reference.cpu.data(),L"CPU: PL1 55 W · PL2 50 W")==0&&!battery_eco.reference.gpu[0]);
 for(auto p:{Profile::Turbo,Profile::Performance,Profile::Quiet}){auto card=hotkeys_model::power_card_text(p,PowerSource::Battery);check(!card.reference.cpu[0]&&!card.reference.gpu[0]);}
 for(unsigned i=0;i<5;++i){auto card=hotkeys_model::power_card_text(static_cast<Profile>(i),PowerSource::UsbPd);check(!card.reference.cpu[0]&&!card.reference.gpu[0]);}
 for(unsigned i=0;i<=100;++i)check(cpu_power_model::percent_text(std::to_wstring(i))==i);
 for(auto s:{L"",L"-1",L"101",L"999",L" 1",L"1a",L"1.5",L"1234"})check(!cpu_power_model::percent_text(s));
 check(cpu_power_model::percent_text(L"025")==25);
 using CpuValues=std::array<std::optional<unsigned>,4>;CpuValues old{5,100,25,2},low{5,10,80,0};check(cpu_power_model::valid(old,low));check(cpu_power_model::order(old,low)[0]==0);check(cpu_power_model::order(low,CpuValues{90,100,25,2})[0]==1);check(!cpu_power_model::valid(old,CpuValues{50,10,80,0}));check(!cpu_power_model::valid(old,CpuValues{0,0,80,0}));check(!cpu_power_model::valid(old,CpuValues{5,100,101,0}));check(!cpu_power_model::valid(old,CpuValues{5,100,80,7}));check(!cpu_power_model::valid(old,CpuValues{5,100,std::nullopt,0}));check(cpu_power_model::valid(CpuValues{5,100,std::nullopt,2},CpuValues{5,10,std::nullopt,0}));
 for(unsigned mask=1;mask<=31;++mask){for(unsigned i=0;i<5;++i){auto before=static_cast<Profile>(i);auto got=predator::next_available_profile(before,PowerSource::AC,mask);auto c=predator::next_ac_profile(before);std::optional<Profile> expected;for(int n=0;n<4;++n){if(mask&predator::profile_bit(*c)){expected=c;break;}c=predator::next_ac_profile(*c);}check(got==expected);if(got)check(*got!=before);}}
 check(!predator::next_available_profile(Profile::Eco,PowerSource::AC,0));check(!predator::next_available_profile(Profile::Eco,PowerSource::AC,32));
 check(predator::next_available_profile(Profile::Balanced,PowerSource::AC,1)==Profile::Turbo);
 check(!predator::next_available_profile(Profile::Balanced,PowerSource::UsbPd,1));
 hotkeys_model::Preferences hot;check(hotkeys_model::valid(hot));hot.profiles=0;check(!hotkeys_model::valid(hot));

 using cooling::Mode;
 check(cooling::mode(0x41)==Mode::Auto);check(cooling::mode(0x82)==Mode::Maximum);check(cooling::mode(0xc3)==Mode::Manual);
 check(cooling::mode(0x43)==Mode::Manual);check(cooling::mode(0xc1)==Mode::Manual);check(cooling::recognized(0x43));check(cooling::recognized(0xc1));check(cooling::recognized(0x42));check(cooling::recognized(0x81));check(!cooling::recognized(0xff));
 check(cooling::valid({Mode::Manual,50,100}));check(cooling::valid({Mode::Manual,49,100}));check(cooling::valid({Mode::Manual,0,0}));check(!cooling::valid({Mode::Manual,50,101}));check(cooling::valid({Mode::Auto}));check(cooling::valid({Mode::Maximum}));check(cooling::valid({Mode::Manual,75,90,0}));check(!cooling::valid({Mode::Manual,75,90,2}));check(!cooling::valid({Mode::Auto,75,90,0}));
 for(unsigned m=0;m<4;++m)check(cooling::manual_mask(cooling::manual_behavior(m))==m);
 check(cooling::valid({Mode::Manual,0,10,0,1,0x43}));check(!cooling::valid({Mode::Manual,0,10,1,1,0x43}));
 check(cooling::valid({Mode::Manual,10,0,1,2,0xc1}));check(!cooling::valid({Mode::Manual,10,0,1,2,0xc3}));
 check(cooling::valid({Mode::Manual,0,0,-1,2,0xc3}));check(cooling::valid({Mode::Auto,0,0,-1,0,0x43}));check(!cooling::valid({Mode::Manual,0,0,-1,0,0x43}));check(!cooling::valid({Mode::Manual,0,0,-1,4,0x43}));check(cooling::panel_height(true)>cooling::panel_height(false));
 check(cooling::monitor(true,false,false));check(!cooling::monitor(false,false,false));check(!cooling::monitor(true,true,false));check(!cooling::monitor(true,false,true));
 std::atomic<bool> sample{false};check(sensor_read_allowed());check(!sensor_read_allowed(&sample));sample.store(true);check(sensor_read_allowed(&sample));sample.store(false);check(!sensor_read_allowed(&sample));
 check(cooling_interval_ms()==1000);
 Sensors cached{};auto channel=SensorChannel::CpuTemperature;
 for(unsigned i=0;i<5;++i){check(static_cast<unsigned>(channel)==i);update_sensor(cached,channel,static_cast<uint16_t>(i+10));channel=next_sensor(channel);}
 check(channel==SensorChannel::CpuTemperature);check(cached.cpu_c==10&&cached.cpu_rpm==11&&cached.gpu_c==12&&cached.gpu_rpm==13&&cached.auxiliary_c==14);
 update_sensor(cached,SensorChannel::GpuTemperature,std::nullopt);check(!cached.gpu_c&&cached.cpu_c==10&&cached.cpu_rpm==11&&cached.gpu_rpm==13&&cached.auxiliary_c==14);
 BatteryRefresh refresh;check(!refresh.take(true,true,false,false));
 refresh.request(false);check(!refresh.take(true,true,false,false));
 refresh.request(true);refresh.request(true);
 check(!refresh.take(true,false,false,false));check(!refresh.take(true,true,true,false));
 check(refresh.take(true,true,false,false));check(!refresh.take(true,true,false,false));
 refresh.request(true);check(!refresh.take(false,true,false,false));check(!refresh.take(true,true,false,false));
 refresh.request(true);check(!refresh.take(true,true,false,true));check(!refresh.take(true,true,false,false));
 refresh.request(true);refresh.cancel();check(!refresh.take(true,true,false,false));
 refresh.request(true);check(refresh.take(true,true,false,false));
 check(post_animation_command(false)==0x0006);check(post_animation_command(true)==0x0106);
 check(!decode_post_animation(0));check(decode_post_animation(0x100));
 for(auto raw:{2ULL,0x101ULL,0x200ULL,0xff00ULL,0x10000ULL})reject([raw]{decode_post_animation(raw);});
 check(!valid(Field::PostAnimation,2));
 // Every RGB effect layout uses one model for coordinates and height.
 auto direct=layout::rgb_layout(false,false,true), dynamic=layout::rgb_layout(true,false,false), breathing=layout::rgb_layout(true,false,true), wave=layout::rgb_layout(true,true,false);
 check(direct.height==direct.color+25+layout::margin);
 check(dynamic.height==dynamic.brightness+28+layout::margin);
 check(breathing.height-direct.height==56);
 check(wave.height==wave.direction+28+layout::margin);
 check(direct.brightness==249+layout::rgb_actions_extra+layout::header_extra&&breathing.brightness==305+layout::rgb_actions_extra+layout::header_extra);
 check(layout::rgb_actions_y+layout::rgb_actions_height<layout::devices_y);
 check(layout::devices_y+34<direct.effect_label);
 check(layout::prefs_top(false,false)>=layout::battery_header_y+layout::battery_header_height);
 check(layout::battery_header_y==layout::windows_lock_y+37);
 for(bool battery:{false,true})for(bool cpu:{false,true})for(bool prefs:{false,true}){
  check(layout::prefs_top(battery,false)>=layout::battery_header_y+layout::battery_header_height);
  check(layout::system_panel_height(battery,cpu,prefs)==layout::panel_height(battery)+layout::cpu_extra_height(cpu,prefs));
 }
 check(layout::system_panel_height(false,false,false)==263);
 check(layout::system_panel_height(false,false,true)-layout::system_panel_height(false,false,false)==69);
 check(direct.divider>direct.brightness+28&&direct.color>direct.picker+32);
 check(wave.direction>wave.brightness+28);
 check(layout::navigation_top+layout::navigation_height<layout::panel_top);
 check(layout::system_extra(false,false,false,false)==layout::cpu_extra_height(false,false)+40);
 check(layout::system_extra(false,false,true,false)-layout::system_extra(false,false,false,false)==layout::credits_body_height);
 check(layout::system_extra(false,false,false,true)-layout::system_extra(false,false,false,false)==76);
 check(layout::system_height(false)==370);
 check(layout::system_height(true)==594);
 check(layout::viewport_height(805,600)==600);
 check(layout::viewport_height(400,600)==400);
 check(layout::scroll_limit(674,469)==205);
 check(layout::clamp_scroll(999,674,469)==205);
 check(layout::clamp_scroll(-1,674,469)==0);
 check(layout::clamp_scroll(50,400,600)==0);
 check(layout::battery_limit_y>=layout::combo_offset+layout::combo_closed_height+9);
 check(layout::battery_limit_y==layout::overdrive_y);
 check(layout::overdrive_y+30<=layout::timer_y);
 check(layout::timer_y==layout::post_y);
 check(layout::post_y+30<=layout::windows_lock_y);check(layout::windows_lock_y+30<=layout::battery_header_y);
 check(layout::battery_header_y+layout::battery_header_height<layout::telemetry_top);
 check(layout::panel_height(true)>=layout::telemetry_top+(layout::telemetry_count/2-1)*layout::telemetry_step+layout::telemetry_height);

 check(layout::telemetry_count==14&&layout::calibration_index==13);
 check(layout::calibration_note_y>=layout::telemetry_top+(layout::telemetry_count/2)*layout::telemetry_step);
 check(battery_capacity(0,true)==0);check(!battery_capacity(123,false));check(!battery_capacity(0xffffffffu,true));
 check(!battery_voltage(0));check(!battery_voltage(0xffffffffu));check(battery_voltage(16420)==16420);
 check(!battery_rate((std::numeric_limits<int32_t>::min)(),true));check(!battery_rate(100,false));check(battery_rate(0,true)==0);
 BatteryTelemetry b;b.voltage_mv=16000;b.rate_mw=-24000;b.full_mwh=90000;b.remaining_mwh=45000;
 check(battery_current_a(b)==-1.5);check(battery_charge_percent(b)==50.0);b.remaining_mwh=91000;check(!battery_charge_percent(b));b.voltage_mv.reset();check(!battery_current_a(b));

 check(battery_cycle_count(16)==16);check(!battery_cycle_count(0));check(!battery_cycle_count(0xffffffffu));
 check(!battery_temperature_c(0));check(!battery_temperature_c(0xffffffffu));check(!battery_temperature_c(1000));
 check(std::abs(*battery_temperature_c(2982)-25.05)<0.001);
 auto acer_temp=acer_battery_temperature_c(true,2963);check(acer_temp.has_value());check(std::abs(*acer_temp-23.15)<0.001);
 auto dcom_temp=acer_battery_temperature_c(std::nullopt,2964);check(dcom_temp.has_value());check(std::abs(*dcom_temp-23.25)<0.001);
 check(!acer_battery_temperature_c(std::nullopt,0));check(!acer_battery_temperature_c(std::nullopt,0xffffffffULL));check(!acer_battery_temperature_c(std::nullopt,0x100000b94ULL));
 check(!acer_battery_temperature_c(false,2963));check(!acer_battery_temperature_c(true,0));
 check(!acer_battery_temperature_c(true,0xffffffffULL));check(!acer_battery_temperature_c(true,0x100000b93ULL));
 for(int i=0;i<3;++i){auto m=mux_mode(i);check(mux_index(m)==i);check(mux_command(m)==static_cast<unsigned>((i+1)*256+2));}
 for(int i=0;i<4;++i){auto u=usb_mode(i);check(usb_index(u)==i);check(usb_index(decode_usb(usb_command(u)&~255ULL))==i);}
 check(!usb_mode(0).enabled&&usb_mode(0).cutoff==0);check(usb_index({false,10})==0);check(usb_index({false,20})==0);
 reject([]{mux_mode(-1);});reject([]{mux_mode(3);});reject([]{usb_mode(4);});reject([]{usb_index({true,0});});
 for(auto f:{Field::Mux,Field::Battery,Field::Usb,Field::Overdrive,Field::PostAnimation}){check(can_apply(f,0,1,false,true));check(!can_apply(f,0,0,false,true));check(!can_apply(f,std::nullopt,1,false,true));check(!can_apply(f,0,1,true,true));check(!can_apply(f,0,1,false,false));check(!can_apply(f,0,-1,false,true));check(!can_apply(f,99,1,false,true));}
 check(!valid(Field::Battery,2));check(!valid(Field::Overdrive,2));check(!valid(Field::Mux,3));check(!valid(Field::Usb,4));std::cout<<"OK\n";
}
