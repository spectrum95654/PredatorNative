#include "preferences_model.hpp"
#include <iostream>
#include <stdexcept>
using namespace preferences_model;
void check(bool value){if(!value)throw std::runtime_error("Unified preferences test failed");}
template<class F> void reject(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("Invalid unified settings accepted");}
int main(){
 Settings empty{};auto text=encode(empty);check(encode(decode(text))==text);check(rgb::active_reports(decode(text).lighting).empty());
 Settings s{};s.lighting=rgb::default_preferences();s.lighting.muted=true;s.hotkeys={5,11,1,false};auto encoded=encode(s);auto saved=decode(encoded);check(encode(saved)==encoded);check(saved.lighting.muted&&rgb::complete(saved.lighting));
 auto edited=saved;edited.hotkeys.action=2;check(rgb::encode(decode(encode(edited)).lighting)==rgb::encode(s.lighting));
 edited=saved;edited.lighting.muted=false;check(hotkeys_model::encode(decode(encode(edited)).hotkeys)==hotkeys_model::encode(s.hotkeys));
 auto crlf=encoded;for(size_t pos=0;(pos=crlf.find('\n',pos))!=std::string::npos;pos+=2)crlf.insert(pos,1,'\r');check(encode(decode(crlf))==encoded);
 reject([&]{decode("");});reject([&]{decode("rgb_version=2\n");});reject([&]{decode(encoded+"[RGB]\n");});reject([&]{decode(encoded+"[Other]\n");});reject([&]{decode(encoded.substr(0,encoded.find("[Hotkeys]")));});reject([&]{auto bad=encoded;bad.replace(bad.find("config_version=3"),16,"config_version=2");decode(bad);});reject([&]{decode(encoded+"tray=1\n");});reject([&]{decode(std::string(9217,'x'));});
 std::cout<<"Unified settings: round trip, empty RGB, section preservation, strict validation\n";
}
