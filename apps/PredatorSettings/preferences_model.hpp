#pragma once
#include <array>
#include <string>
#include <string_view>
#include <stdexcept>
#include "hotkeys_model.hpp"
#include "rgb_preferences.hpp"
namespace preferences_model {
struct Settings {rgb::Preferences lighting;hotkeys_model::Preferences hotkeys;};
inline std::string encode(const Settings& s){return "[General]\nconfig_version=3\n[RGB]\n"+rgb::encode(s.lighting)+"[Hotkeys]\n"+hotkeys_model::encode(s.hotkeys);}
inline Settings decode(std::string_view text){
 if(text.size()>9216)throw std::runtime_error("Settings too large");
 std::array<std::string,3> body;unsigned seen=0;int section=-1;
 while(!text.empty()){
  auto end=text.find('\n');auto line=text.substr(0,end);text=end==text.npos?std::string_view{}:text.substr(end+1);
  if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
  if(line.empty())continue;
  if(line.front()=='['){if(line=="[General]")section=0;else if(line=="[RGB]")section=1;else if(line=="[Hotkeys]")section=2;else throw std::runtime_error("Unknown section");const auto bit=1u<<section;if(seen&bit)throw std::runtime_error("Duplicate section");seen|=bit;}
  else {if(section<0)throw std::runtime_error("Missing section");body[section].append(line);body[section]+='\n';}
 }
 if(seen!=7||body[0]!="config_version=3\n")throw std::runtime_error("Invalid settings version/sections");
 return {rgb::decode(body[1]),hotkeys_model::decode(body[2])};
}
}
