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
#include "cpu_presets.hpp"
#include "cooling_model.hpp"
namespace preferences_model {
struct WindowPosition {int x=0,y=0;};
inline bool operator==(WindowPosition a,WindowPosition b){return a.x==b.x&&a.y==b.y;}
inline bool operator!=(WindowPosition a,WindowPosition b){return !(a==b);}
struct Settings {rgb::Preferences lighting=rgb::default_preferences();hotkeys_model::Preferences hotkeys;std::optional<WindowPosition> window{};thermal_model::Settings thermal{};cpu_presets::Settings cpu{};predator::cooling::Preferences cooling{};};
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
inline std::string encode(const Settings& s){if(!predator::cooling::valid(s.cooling))throw std::runtime_error("Invalid cooling preferences");return "[General]\nSchemaVersion=2\n[RGB]\n"+rgb::encode(s.lighting)+"[Hotkeys]\n"+hotkeys_model::encode(s.hotkeys)+(s.window?"[Window]\nx="+std::to_string(s.window->x)+"\ny="+std::to_string(s.window->y)+"\n":std::string{})+"[Thermal]\n"+thermal_model::encode(s.thermal)+"[CpuPower]\n"+cpu_presets::encode(s.cpu)+"[Cooling]\nCpuSpeed="+std::to_string(s.cooling.cpu)+"\nGpuSpeed="+std::to_string(s.cooling.gpu)+"\nManualMask="+std::to_string(s.cooling.mask)+"\n"; }
inline Settings decode(std::string_view text){
 Settings s;std::array<std::string,7> body;int section=-1;bool recognized=false;
 while(!text.empty()){
  auto end=text.find('\n');auto line=text.substr(0,end);text=end==text.npos?std::string_view{}:text.substr(end+1);
  if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);if(line.empty()||line.front()==';'||line.front()=='#')continue;
  if(line.front()=='['){section=-1;constexpr std::string_view names[]={"[General]","[RGB]","[Hotkeys]","[Window]","[Thermal]","[CpuPower]","[Cooling]"};for(int i=0;i<7;++i)if(line==names[i]){section=i;recognized=true;break;}}
  else if(section>=0){body[section].append(line);body[section]+='\n';}
 }
 if(!recognized)throw std::runtime_error("Unrecognized settings");
 auto lines=[](std::string_view text,auto fn){while(!text.empty()){auto end=text.find('\n');auto line=text.substr(0,end);text=end==text.npos?std::string_view{}:text.substr(end+1);if(!line.empty())fn(line);}};
 lines(body[0],[](auto l){if(l.substr(0,14)=="SchemaVersion="&&l!="SchemaVersion=1"&&l!="SchemaVersion=2")throw std::runtime_error("Unsupported settings schema");});
 s.lighting=rgb::decode(body[1],true);
 lines(body[2],[&](auto l){try{if(l.substr(0,9)=="profiles=")s.hotkeys.profiles=hotkeys_model::decode(std::string(l)+"\n").profiles;else if(l.substr(0,14)=="eco_threshold=")s.hotkeys.eco_threshold=hotkeys_model::decode("profiles=31\n"+std::string(l)+"\n").eco_threshold;}catch(const std::exception&){} });
 if(!body[3].empty())try{s.window=decode_window(body[3]);}catch(const std::exception&){}
 try{if(!body[4].empty())s.thermal=thermal_model::decode(body[4]);}catch(const std::exception&){
  lines(body[4],[&](auto l){try{auto pos=l.find('=');if(pos==l.npos)return;auto key=l.substr(0,pos),value=l.substr(pos+1);if(key=="Selected"){auto n=thermal_model::number(value);if(n<4)s.thermal.selected=n;}else if(key.size()==5&&key.substr(0,4)=="Slot"&&key.back()>='1'&&key.back()<='4')s.thermal.slots[key.back()-'1']=thermal_model::decode_profile(value);else if(key.size()==8&&key.substr(0,7)=="Archive"&&key.back()>='5'&&key.back()<='8'){(void)thermal_model::decode_profile(value);s.thermal.archived[key.back()-'5']=std::string(value);}}catch(const std::exception&){} });
 }
 lines(body[5],[&](auto l){try{if(l.substr(0,9)=="Selected="&&l.size()==10&&l[9]>='0'&&l[9]<='8')s.cpu.selected=l[9]-'0';else if(l.substr(0,8)=="Custom1=")s.cpu.custom[0]=cpu_presets::parse(l.substr(8));else if(l.substr(0,8)=="Custom2=")s.cpu.custom[1]=cpu_presets::parse(l.substr(8));}catch(const std::exception&){} });
 lines(body[6],[&](auto l){auto pos=l.find('=');if(pos==l.npos)return;unsigned n=0;auto v=l.substr(pos+1);auto r=std::from_chars(v.data(),v.data()+v.size(),n);if(r.ec!=std::errc{}||r.ptr!=v.data()+v.size())return;auto k=l.substr(0,pos);if(k=="CpuSpeed"&&n<=100)s.cooling.cpu=n;else if(k=="GpuSpeed"&&n<=100)s.cooling.gpu=n;else if(k=="ManualMask"&&n>=1&&n<=3)s.cooling.mask=n;});
 return s;
}
}
