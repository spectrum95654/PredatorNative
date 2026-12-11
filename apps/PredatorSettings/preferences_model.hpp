#pragma once
#include <array>
#include <optional>
#include <charconv>
#include <algorithm>
#include <string>
#include <string_view>
#include <stdexcept>
#include "hotkeys_model.hpp"
#include "rgb_preferences.hpp"
#include "thermal_model.hpp"
namespace preferences_model {
struct WindowPosition {int x=0,y=0;};
inline bool operator==(WindowPosition a,WindowPosition b){return a.x==b.x&&a.y==b.y;}
inline bool operator!=(WindowPosition a,WindowPosition b){return !(a==b);}
inline WindowPosition clamp_position(WindowPosition p,int left,int top,int right,int bottom,int width,int height){return {std::clamp(p.x,left,(std::max)(left,right-width)),std::clamp(p.y,top,(std::max)(top,bottom-height))};}
struct Settings {rgb::Preferences lighting=rgb::default_preferences();hotkeys_model::Preferences hotkeys;std::optional<WindowPosition> window{};thermal_model::Settings thermal{};};
inline WindowPosition decode_window(std::string_view text){
 WindowPosition p;unsigned seen=0;
 while(!text.empty()){
  auto end=text.find('\n');auto line=text.substr(0,end);text=end==text.npos?std::string_view{}:text.substr(end+1);
  if(line.size()<3||line[1]!='='||(line[0]!='x'&&line[0]!='y'))throw std::runtime_error("Invalid window coordinate");
  unsigned bit=line[0]=='x'?1u:2u;if(seen&bit)throw std::runtime_error("Duplicate coordinate");seen|=bit;
  int value=0;auto r=std::from_chars(line.data()+2,line.data()+line.size(),value);
  if(r.ec!=std::errc{}||r.ptr!=line.data()+line.size()||value< -1000000||value>1000000)throw std::runtime_error("Invalid window coordinate");
  (bit==1?p.x:p.y)=value;
 }
 if(seen!=3)throw std::runtime_error("Missing window coordinate");
 return p;
}
inline std::string encode(const Settings& s){return "[General]\nSchemaVersion=1\n[RGB]\n"+rgb::encode(s.lighting)+"[Hotkeys]\n"+hotkeys_model::encode(s.hotkeys)+(s.window?"[Window]\nx="+std::to_string(s.window->x)+"\ny="+std::to_string(s.window->y)+"\n":std::string{})+"[Thermal]\n"+thermal_model::encode(s.thermal); }
inline Settings decode(std::string_view text){
 if(text.size()>16384)throw std::runtime_error("Settings too large");
 std::array<std::string,5> body;unsigned seen=0;int section=-1;
 while(!text.empty()){
  auto end=text.find('\n');auto line=text.substr(0,end);text=end==text.npos?std::string_view{}:text.substr(end+1);
  if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
  if(line.empty())continue;
  if(line.front()=='['){if(line=="[General]")section=0;else if(line=="[RGB]")section=1;else if(line=="[Hotkeys]")section=2;else if(line=="[Window]")section=3;else if(line=="[Thermal]")section=4;else throw std::runtime_error("Unknown section");const auto bit=1u<<section;if(seen&bit)throw std::runtime_error("Duplicate section");seen|=bit;}
  else {if(section<0)throw std::runtime_error("Missing section");body[section].append(line);body[section]+='\n';}
 }
 if((seen&7)!=7||body[0]!="SchemaVersion=1\n")throw std::runtime_error("Invalid settings version/sections");
 Settings s{rgb::decode(body[1]),hotkeys_model::decode(body[2])};if(!rgb::complete(s.lighting))throw std::runtime_error("Incomplete RGB settings");if(seen&8)s.window=decode_window(body[3]);if(seen&16)s.thermal=thermal_model::decode(body[4]);return s;
}
}
