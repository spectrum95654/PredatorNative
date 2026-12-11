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
 reject([&]{decode("");});reject([&]{auto bad=encoded;bad.replace(bad.find("SchemaVersion=1"),15,"config_version=3");decode(bad);});reject([&]{decode("rgb_version=2\n");});reject([&]{decode(encoded+"[RGB]\n");});reject([&]{decode(encoded+"[Other]\n");});reject([&]{decode(encoded.substr(0,encoded.find("[Hotkeys]")));});reject([&]{auto bad=encoded;bad.replace(bad.find("SchemaVersion=1"),15,"SchemaVersion=2");decode(bad);});reject([&]{decode(encoded+"tray=1\n");});reject([&]{decode(std::string(9217,'x'));});
 s.window=WindowPosition{-1200,42};auto with_window=encode(s);check(decode(with_window).window==s.window);check(!decode(encoded).window);
 check(clamp_position({-1500,900},-1280,0,0,720,520,400)==WindowPosition{-1280,320});
 check(clamp_position({100,100},0,0,300,200,520,400)==WindowPosition{0,0});
 reject([&]{decode(encoded+"[Window]\nx=1\n");});reject([&]{decode(encoded+"[Window]\nx=1\ny=2\nx=3\n");});reject([&]{decode(encoded+"[Window]\nx=99999999999\ny=2\n");});
 reject([&]{auto incomplete=s;incomplete.lighting={};decode(encode(incomplete));});
 std::cout<<"Unified settings: defaults, round trip, section preservation, strict validation\n";
}
