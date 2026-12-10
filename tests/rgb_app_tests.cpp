#include "rgb_preferences.hpp"
#include "rgb_queue.hpp"
#include <stdexcept>
#include <iostream>
#include <chrono>
#include <fstream>
using namespace rgb;
void check(bool b){if(!b)throw std::runtime_error("RGB app test failed");}
int main(){
 // Unknown/in-flight hardware state must never show or toggle a switch.
 check(!timer_switch_value({},false)&&!timer_switch_request({},false));
 check(!timer_switch_value(0,true)&&!timer_switch_value(30,true));
 check(timer_switch_value(0,false)==false&&timer_switch_value(30,false)==true);
 check(timer_switch_request(0,false)==30u&&timer_switch_request(30,false)==0u);
 check(timer_switch_request(0,true)==0u&&timer_switch_request(30,true)==30u);
 check(!timer_switch_value(15,false)&&!timer_switch_request(15,false));

 // v0.5.9: stale timer, multiple edits, edits arriving during a worker, and close.
 EditQueue queue;check(!queue.pending()&&queue.take(0)==0);check(!queue.mark(3,0));
 check(queue.mark(0,100));check(queue.remaining(100)==300);check(queue.mark(1,250));
 check(queue.take(400)==0&&queue.remaining(400)==150);check(queue.take(550)==3&&!queue.pending());
 check(queue.mark(2,600));check(queue.mark(2,650));check(queue.take(949)==0);check(queue.take(950)==4);check(queue.take(950)==0);
 check(queue.mark(1,1000));check(queue.take(1001,true)==2&&!queue.pending());
 const std::uint64_t long_uptime=0x100000000ULL;check(queue.mark(0,long_uptime));check(queue.take(long_uptime+299)==0);check(queue.take(long_uptime+300)==1);
 for(auto v:{L"",L"A",L"AABB",L"00000",L"0000000",L"#112233",L"00000G",L" 00000"})check(!parse_hex_color(v));
 auto black_color=parse_hex_color(L"000000");auto mixed=parse_hex_color(L"aB09fF");
 check(black_color&&same_color(*black_color,{0,0,0}));check(mixed&&same_color(*mixed,{0xab,9,255}));
 check(!same_color(*mixed,*black_color));

 check(parse_slider_value(L"0",0,100)==0u);check(parse_slider_value(L"100",0,100)==100u);check(parse_slider_value(L"041",0,100)==41u);
 for(auto v:{L"",L"-1",L"101",L"1000",L"1.5",L"a",L" 5"})check(!parse_slider_value(v,0,100));
 for(auto target:{LedTarget::Keyboard,LedTarget::Button,LedTarget::Lid}){auto hi=speed_max(target);check(parse_slider_value(L"1",1,hi)==1u);check(parse_slider_value(std::to_wstring(hi),1,hi)==hi);check(!parse_slider_value(L"0",1,hi));check(!parse_slider_value(std::to_wstring(hi+1),1,hi));}
 auto z=empty_zones();check(collect(z,{}).lights.empty());for(auto& a:z)a.enabled=true;auto p=collect(z,0);check(p.lights.size()==3&&p.lights[0].mask==15&&p.keyboard_timeout==0);z[1].light.color={1,2,3};p=collect(z,30);check(p.lights.size()==4);auto z2=expand(decode_hardware_preferences(encode_hardware_preferences(p)));for(size_t i=0;i<6;++i)check(z2[i].enabled&&led_effect(z2[i].light)==led_effect(z[i].light));z[4].enabled=false;check(!expand(collect(z,{}))[4].enabled);p.profile=Profile::Eco;try{validate_rgb(p);return 1;}catch(const std::invalid_argument&){}z[0].light.mask=3;try{collect(z,{});return 1;}catch(const std::invalid_argument&){}// A dynamic mode must produce one full-keyboard command, not four commands.
 for(auto effect:{LedEffect::Breathing,LedEffect::Neon,LedEffect::OperatingMode,LedEffect::Wave,LedEffect::Shifting,LedEffect::Zoom,LedEffect::Meteor,LedEffect::Twinkling}){
  auto all=empty_zones();for(unsigned i=0;i<4;++i){all[i].enabled=true;auto& l=all[i].light;l.effect=effect;l.speed=effect==LedEffect::OperatingMode?0:3;l.brightness=effect==LedEffect::OperatingMode?0:50;}
  auto g=collect(all,{});check(g.lights.size()==1&&g.lights[0].mask==15&&led_effect(g.lights[0])[9]==0x0f);
  auto loaded=expand(decode_hardware_preferences(encode_hardware_preferences(g)));check(collect(loaded,{}).lights.size()==1);
  HardwarePreferences split;for(unsigned i=0;i<4;++i)split.lights.push_back(all[i].light);check(canonical_rgb(split).lights.size()==1);
  all[3].enabled=false;try{collect(all,{});return 1;}catch(const std::invalid_argument&){}all[3].enabled=true;
  all[3].light.effect=LedEffect::Static;all[3].light.speed=0;try{collect(all,{});return 1;}catch(const std::invalid_argument&){}
  split.lights[3].color={9,8,7};try{canonical_rgb(split);return 1;}catch(const std::invalid_argument&){}
 }
 // v0.5.3: only Wave exposes direction; normalize legacy non-Wave values without changing the common protocol.
 for(auto effect:{LedEffect::Static,LedEffect::Breathing,LedEffect::Neon,LedEffect::OperatingMode,LedEffect::Wave,LedEffect::Shifting,LedEffect::Zoom,LedEffect::Meteor,LedEffect::Twinkling}){
  check(has_direction(effect)==(effect==LedEffect::Wave));
  auto a=empty_zones();for(unsigned i=0;i<4;++i){a[i].enabled=true;auto& l=a[i].light;l.effect=effect;l.speed=effect==LedEffect::Static||effect==LedEffect::OperatingMode?0:3;l.brightness=effect==LedEffect::OperatingMode?0:50;l.direction=l.speed?1:0;}
  auto g=collect(a,{});check(g.lights.size()==1&&g.lights[0].mask==15&&led_effect(g.lights[0])[5]==(effect==LedEffect::Wave?1:0));
  HardwarePreferences legacy;auto light=a[0].light;light.mask=15;legacy.lights.push_back(light);
  auto canonical=canonical_rgb(decode_hardware_preferences(encode_hardware_preferences(legacy)));check(canonical.lights[0].direction==(effect==LedEffect::Wave?1u:0u));
  check(expand(legacy)[0].light.direction==canonical.lights[0].direction);
 }
 for(auto target:{LedTarget::Button,LedTarget::Lid}){HardwarePreferences legacy;legacy.lights.push_back({target,1,LedEffect::Neon,50,3,1,{1,2,3}});check(canonical_rgb(legacy).lights[0].direction==0);}
 // Static colors may remain independent. Separate timer metadata must roundtrip.
 auto all=empty_zones();for(unsigned i=0;i<4;++i){all[i].enabled=true;all[i].light.color={static_cast<uint8_t>(i+1),0,0};}auto stat=collect(all,30);check(stat.lights.size()==4&&stat.keyboard_timeout==30);
 auto restored=decode_hardware_preferences(encode_hardware_preferences(stat));check(canonical_rgb(restored).keyboard_timeout==30);
 auto init=keyboard_init();check(init[0]==0xa0&&init[2]==0xa0&&init[3]==0);init[2]=0xe0;validate_keyboard_init(init);init[3]=1;try{validate_keyboard_init(init);return 1;}catch(const std::runtime_error&){}
 auto malformed=keyboard_read();try{decode_keyboard(malformed);return 1;}catch(const std::runtime_error& e){check(std::string(e.what()).find("A0 00 A0 0A")!=std::string::npos);}
 // v0.5.6 restores the native brightness byte for the mode button.
 for(unsigned b:{0u,10u,50u,100u}){HardwarePreferences old;old.lights.push_back({LedTarget::Button,1,LedEffect::Static,b,0,0,{4,4,4}});auto normalized=canonical_rgb(old);check(normalized.lights[0].brightness==b);check(expand(old)[4].light.brightness==b);auto wire=led_wire_effect(normalized.lights[0],{LedTarget::Button,1,0x3b});check(wire[3]==b);if(b)check(wire[6]==4&&wire[7]==4&&wire[8]==4);else check(wire[2]==1&&wire[6]==0&&wire[7]==0&&wire[8]==0);}
 HardwarePreferences black;black.lights.push_back({LedTarget::Button,1,LedEffect::Static,100,0,0,{0,0,0}});check(led_wire_effect(canonical_rgb(black).lights[0],{LedTarget::Button,1,0x3b})==LedReport{0xa4,0x65,2,100,0,0,0,0,0,1,0});
 for(auto target:{LedTarget::Keyboard,LedTarget::Button,LedTarget::Lid}){check(speed_max(target)==(target==LedTarget::Keyboard?9:5));for(unsigned b:{1u,50u,100u})for(unsigned speed=1;speed<=speed_max(target);++speed){LedSettings l{target,1,LedEffect::Breathing,b,speed,0,{4,4,4}};check(led_effect(l)[3]==b&&led_effect(l)[4]==speed);}}
 Report ack;ack.fill(0xff);ack[0]=0xa0;ack[1]=0;ack[2]=0xe0;ack[3]=0x0a;ack[4]=0;
 validate_keyboard_write_ack(ack);try{decode_keyboard(ack);return 1;}catch(const std::runtime_error&){}
 auto bad=ack;bad[3]=0x09;try{validate_keyboard_write_ack(bad);return 1;}catch(const std::runtime_error&){}
 bad=ack;bad[7]=0;try{validate_keyboard_write_ack(bad);return 1;}catch(const std::runtime_error&){}
 auto readback=ack;readback[5]=0;readback[6]=2;readback[7]=1;readback[8]=0;readback[9]=100;readback[10]=0;readback[11]=30;readback[12]=0;
 auto state=decode_keyboard(readback);check(state.state==1&&state.brightness==100&&state.timeout==30);
 check(keyboard_write(50,30)==Report{0xa0,0,0xa0,0x0a,0,1,2,1,0,50,0,30,0});
 check(keyboard_write(50,0)==Report{0xa0,0,0xa0,0x0a,0,1,2,1,0,50,0,0,0});
 // v0.5.7 automatic application is scoped to one device and preserves timer metadata.
 auto before=collect(all,30);auto aux=empty_zones();aux[4].enabled=true;aux[4].light.color={4,4,4};auto wanted=collect(aux,{});
 auto merged=replace_target(before,wanted,LedTarget::Button);check(merged.keyboard_timeout==30&&merged.lights.size()==5);check(!same_target(before,wanted,LedTarget::Button));check(same_target(merged,wanted,LedTarget::Button));
 auto previous_zones=expand(before),merged_zones=expand(merged);for(size_t i=0;i<4;++i)check(led_effect(previous_zones[i].light)==led_effect(merged_zones[i].light));
 auto removed=replace_target(merged,HardwarePreferences{},LedTarget::Button);check(!expand(removed)[4].enabled&&removed.keyboard_timeout==30&&removed.lights.size()==4);
 check(same_target(removed,HardwarePreferences{},LedTarget::Button));
 try{replace_target(before,wanted,LedTarget::Keyboard);return 1;}catch(const std::invalid_argument&){}
 // Equivalent static grouped/split masks do not cause redundant writes.
 auto uniform=empty_zones();for(size_t i=0;i<4;++i)uniform[i].enabled=true;auto grouped=collect(uniform,{});HardwarePreferences split_static;for(size_t i=0;i<4;++i)split_static.lights.push_back(uniform[i].light);check(same_target(grouped,split_static,LedTarget::Keyboard));
 // v0.5.14: session preferences are committed only on normal close.
 struct TempDir {std::filesystem::path path;~TempDir(){std::error_code ec;std::filesystem::remove_all(path,ec);}} temp{std::filesystem::temp_directory_path()/("predator-rgb-close-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))};
 auto ini=temp.path/"settings.ini";
 check(!save_rgb_on_close(ini,{},{}));check(!std::filesystem::exists(temp.path));
 std::filesystem::create_directories(temp.path);save_hardware_preferences(ini,before);
 auto initial=load_rgb_preferences(ini);check(!initial.keyboard_timeout&&initial.lights.size()==4);
 auto pending=replace_target(initial,wanted,LedTarget::Button);
 check(load_hardware_preferences(ini).keyboard_timeout==30); // no write on edit
 check(!save_rgb_on_close(ini,initial,initial));check(load_hardware_preferences(ini).keyboard_timeout==30);
 check(save_rgb_on_close(ini,initial,pending));auto persisted=load_hardware_preferences(ini);
 check(!persisted.keyboard_timeout&&same_target(persisted,wanted,LedTarget::Button));
 check(!save_rgb_on_close(ini,pending,pending));check(!std::filesystem::exists(ini.wstring()+L".tmp"));
 check(!std::filesystem::exists(ini.wstring()+L".bak"));
 check(!save_rgb_on_close(ini,grouped,split_static));
 auto reverted=replace_target(pending,HardwarePreferences{},LedTarget::Button);check(!save_rgb_on_close(ini,initial,reverted));
 // Simulate failure to create a temporary file, preserving the existing INI.
 auto tmp=ini;tmp+=L".tmp";std::filesystem::create_directory(tmp);std::ofstream(tmp/"block")<<"block";
 bool failed=false;try{save_rgb_on_close(ini,pending,initial);}catch(const std::exception&){failed=true;}check(failed);check(same_target(load_rgb_preferences(ini),wanted,LedTarget::Button));
 std::filesystem::remove_all(tmp);check(save_rgb_on_close(ini,pending,initial));check(load_rgb_preferences(ini).lights.size()==4);
 // Persist brightness independently for each device, including inactive OperatingMode.
 for(auto target:{LedTarget::Keyboard,LedTarget::Button,LedTarget::Lid}){
  const auto idx=target_index(target);const unsigned mask=target==LedTarget::Keyboard?15u:1u;
  for(unsigned brightness:{0u,41u,100u}){
   HardwarePreferences normal;normal.lights.push_back({target,mask,LedEffect::Static,brightness,0,0,{1,2,3}});
   check(save_rgb_on_close(ini,{},normal));auto read=load_rgb_preferences(ini);check(editor_brightness(read,read.lights[0])==brightness);
   HardwarePreferences op;op.lights.push_back({target,mask,LedEffect::OperatingMode,0,0,0,{0,0,0}});op.rgb_brightness[idx]=brightness;
   auto next=replace_target(normal,op,target);check(save_rgb_on_close(ini,normal,next));read=load_rgb_preferences(ini);
   check(editor_brightness(read,read.lights[0])==brightness&&led_effect(read.lights[0])[3]==0);
   check(same_target(read,op,target));check(!save_rgb_on_close(ini,read,next));
   auto other=op;other.rgb_brightness[idx]=(brightness+1)%101;check(!same_target(read,other,target));check(save_rgb_on_close(ini,read,other));
   auto back=replace_target(next,normal,target);check(!back.rgb_brightness[idx]);check(save_rgb_on_close(ini,next,back));
   auto invalid=op;invalid.rgb_brightness[idx]=101;try{encode_hardware_preferences(invalid);return 1;}catch(const std::invalid_argument&){}
   op.rgb_brightness[idx].reset();check(editor_brightness(op,op.lights[0])==50);
  }
 }
 std::cout<<"RGB preferences: independent zones, merge, round-trip, scope validation\n";}
