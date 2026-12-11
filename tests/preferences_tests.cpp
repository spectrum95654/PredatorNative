#include "preferences_model.hpp"
#include <iostream>
#include <stdexcept>
using namespace preferences_model;
void check(bool value){if(!value)throw std::runtime_error("Unified preferences test failed");}
template<class F> void reject(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("Invalid unified settings accepted");}
int main(){
 Settings empty{};auto text=encode(empty);check(encode(decode(text))==text);check(rgb::complete(decode(text).lighting));check(rgb::active_reports(decode(text).lighting).size()==3);
 for(auto target:{rgb::LedTarget::Keyboard,rgb::LedTarget::Button,rgb::LedTarget::Lid}){auto m=rgb::remembered(empty.lighting,target,rgb::LedEffect::Static);check(m.brightness==50);for(unsigned i=0;i<rgb::color_count(target,m.effect);++i)check(rgb::same_color(m.colors[i],{255,255,255}));}
 Settings s{};s.lighting=rgb::default_preferences();s.lighting.muted=true;s.hotkeys={5};auto encoded=encode(s);auto saved=decode(encoded);check(encode(saved)==encoded);check(saved.lighting.muted&&rgb::complete(saved.lighting));
 check(saved.hotkeys.profiles==5);
 auto edited=saved;edited.hotkeys.profiles=2;check(rgb::encode(decode(encode(edited)).lighting)==rgb::encode(s.lighting));
 edited=saved;edited.lighting.muted=false;check(hotkeys_model::encode(decode(encode(edited)).hotkeys)==hotkeys_model::encode(s.hotkeys));
 auto crlf=encoded;for(size_t pos=0;(pos=crlf.find('\n',pos))!=std::string::npos;pos+=2)crlf.insert(pos,1,'\r');check(encode(decode(crlf))==encoded);
 reject([&]{decode("");});reject([&]{auto bad=encoded;bad.replace(bad.find("SchemaVersion=1"),15,"config_version=3");decode(bad);});reject([&]{decode("rgb_version=2\n");});reject([&]{decode(encoded+"[RGB]\n");});reject([&]{decode(encoded+"[Other]\n");});reject([&]{decode(encoded.substr(0,encoded.find("[Hotkeys]")));});reject([&]{auto bad=encoded;bad.replace(bad.find("SchemaVersion=1"),15,"SchemaVersion=2");decode(bad);});reject([&]{decode(encoded+"tray=1\n");});reject([&]{decode(std::string(16385,'x'));});
 auto old=encoded.substr(0,encoded.find("[Thermal]"));check(encode(decode(old))==encoded);
 auto therm=saved;therm.thermal.selected=3;auto& profile=therm.thermal.slots[3];profile.name="Frio";profile.seconds=600;profile.quant=5;profile.hysteresis=3;thermal_model::move_point(profile.gpu,2,52,99);auto t=decode(encode(therm));check(t.thermal.selected==3&&t.thermal.slots[3].seconds==600&&t.thermal.slots[3].name=="Frio"&&t.thermal.slots[3].gpu[2].v==70&&t.thermal.slots[3].gpu[2].t==52);check(thermal_model::interpolate(t.thermal.slots[3].gpu,46)==58);check(!thermal_model::hardware_validated&&!thermal_model::cooling_allowed(true)&&thermal_model::cooling_allowed(false));reject([&]{auto bad=therm;bad.thermal.slots[0].seconds=0;encode(bad);});reject([&]{auto bad=therm;bad.thermal.slots[0].name="a|b";encode(bad);});reject([&]{decode(encoded+"Active=1\n");});
 auto curve=thermal_model::default_curve();check(thermal_model::add_point(curve,65,78));check(!thermal_model::add_point(curve,65,78));check(thermal_model::remove_point(curve,4));check(!thermal_model::remove_point(curve,0));check(thermal_model::valid_curve(curve));auto table=thermal_model::compile(curve,5);check(table[0]==40&&table[70]==100&&table[35]==80);thermal_model::Control controller{table,2};check(controller.sample(70)==85);check(controller.sample(69)==85);check(controller.sample(63)==80);check(controller.sample(80)==100);
 std::string legacy="Selected=7\n";for(unsigned i=1;i<=8;++i)legacy+="Slot"+std::to_string(i)+"=5|Perfil "+std::to_string(i)+"|40,45,55,70,85,100|40,45,55,70,85,100\n";auto migrated=thermal_model::decode(legacy);check(migrated.selected==0&&migrated.slots[0].name=="Silencioso"&&migrated.slots[0].seconds==300&&migrated.slots[0].cpu.back().t==100&&!migrated.archived[3].empty());check(thermal_model::encode(thermal_model::decode(thermal_model::encode(migrated)))==thermal_model::encode(migrated));
 s.window=WindowPosition{-1200,42};auto with_window=encode(s);check(decode(with_window).window==s.window);check(!decode(encoded).window);
 check(clamp_position({-1500,900},-1280,0,0,720,520,400)==WindowPosition{-1280,320});
 check(clamp_position({100,100},0,0,300,200,520,400)==WindowPosition{0,0});
 reject([&]{decode(encoded+"[Window]\nx=1\n");});reject([&]{decode(encoded+"[Window]\nx=1\ny=2\nx=3\n");});reject([&]{decode(encoded+"[Window]\nx=99999999999\ny=2\n");});
 reject([&]{auto incomplete=s;incomplete.lighting={};decode(encode(incomplete));});
 std::cout<<"Unified settings: defaults, round trip, section preservation, strict validation\n";
}
