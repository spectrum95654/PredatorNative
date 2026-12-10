#include "predator/config.hpp"
#include <fstream>
#include <stdexcept>
#include <array>
#include <charconv>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#endif
namespace predator {
namespace {constexpr std::array<const char*,5> keys{{"osd_enabled","osd_locks","osd_mic","osd_touchpad","osd_profiles"}};
constexpr std::array<bool Preferences::*,5> members{{&Preferences::osd_enabled,&Preferences::osd_locks,&Preferences::osd_mic,&Preferences::osd_touchpad,&Preferences::osd_profiles}};}
std::string encode_preferences(const Preferences& p){std::string out="version=1\n";for(size_t i=0;i<keys.size();++i){out+=keys[i];out+=(p.*members[i]?"=1\n":"=0\n");}return out;}
Preferences decode_preferences(std::string_view text){
 if(text.size()>1024)throw std::runtime_error("Preferences too large");Preferences p;bool version=false;unsigned seen=0;
 while(!text.empty()){auto end=text.find('\n');auto line=text.substr(0,end);text=end==std::string_view::npos?std::string_view{}:text.substr(end+1);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);if(line.empty())continue;
  if(line=="version=1"){if(version)throw std::runtime_error("Duplicate version");version=true;continue;}
  auto eq=line.find('=');if(eq==std::string_view::npos)throw std::runtime_error("Invalid preference");auto key=line.substr(0,eq),val=line.substr(eq+1);bool matched=false;
  for(size_t i=0;i<keys.size();++i)if(key==keys[i]){if((seen&(1u<<i))||(val!="0"&&val!="1"))throw std::runtime_error("Invalid or duplicate preference");p.*members[i]=val=="1";seen|=1u<<i;matched=true;break;}if(!matched)throw std::runtime_error("Unknown preference");
 }if(!version)throw std::runtime_error("Unknown preference version");return p;
}
Preferences load_preferences(const std::filesystem::path& path){if(!std::filesystem::exists(path))return {};std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("Cannot open preferences");std::array<char,1025> data{};in.read(data.data(),data.size());if(in.bad()||in.gcount()>1024)throw std::runtime_error("Cannot read preferences");return decode_preferences(std::string_view(data.data(),static_cast<size_t>(in.gcount())));}
void save_preferences(const std::filesystem::path& path,const Preferences& p){
 auto tmp=path;tmp+=L".tmp"; // single writer (activation instance gate), caller owns directory
 try{{std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out<<encode_preferences(p);out.close();if(!out)throw std::runtime_error("Cannot save preferences");}
#ifdef _WIN32
 if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot replace preferences");
#else
 std::filesystem::rename(tmp,path);
#endif
 }catch(...){std::error_code ec;std::filesystem::remove(tmp,ec);throw;}
}
}

namespace predator {namespace {
void valid_hardware(const HardwarePreferences& p){
 if(p.profile&&static_cast<unsigned>(*p.profile)>4)throw std::invalid_argument("Invalid saved profile");
 if(p.fans){auto f=*p.fans;if(static_cast<unsigned>(f.mode)>6||f.cpu_percent<50||f.cpu_percent>100||f.gpu_percent<50||f.gpu_percent>100)throw std::invalid_argument("Invalid fan preference");}
 if(p.lights.size()>6)throw std::invalid_argument("Too many light preferences");
 unsigned masks[3]{};for(const auto& l:p.lights){led_effect(l);unsigned i=l.target==LedTarget::Keyboard?0:l.target==LedTarget::Button?1:2;if(masks[i]&l.mask)throw std::invalid_argument("Overlapping light preferences");masks[i]|=l.mask;}
 for(size_t i=0;i<p.rgb_brightness.size();++i)if(p.rgb_brightness[i]){
  if(*p.rgb_brightness[i]>100)throw std::invalid_argument("Invalid RGB brightness preference");
  bool found=false;for(const auto& l:p.lights){unsigned j=l.target==LedTarget::Keyboard?0:l.target==LedTarget::Button?1:2;if(j==i&&l.effect==LedEffect::OperatingMode)found=true;}
  if(!found)throw std::invalid_argument("RGB brightness preference without OperatingMode");
 }
 if(p.keyboard_timeout)keyboard_write(0,*p.keyboard_timeout);
 if(p.usb)usb_command(*p.usb);
 if(p.mux)mux_command(*p.mux);
}
std::vector<unsigned> numbers(std::string_view s,size_t count){std::vector<unsigned> v;while(true){auto comma=s.find(',');auto token=s.substr(0,comma);unsigned n=0;auto r=std::from_chars(token.data(),token.data()+token.size(),n);if(token.empty()||r.ec!=std::errc{}||r.ptr!=token.data()+token.size()||v.size()>=count)throw std::runtime_error("Invalid preference number");v.push_back(n);if(comma==std::string_view::npos)break;s.remove_prefix(comma+1);}if(v.size()!=count)throw std::runtime_error("Invalid preference arity");return v;}
bool boolean(unsigned v){if(v>1)throw std::runtime_error("Invalid boolean preference");return v==1;}
}
std::string encode_hardware_preferences(const HardwarePreferences& p){
 valid_hardware(p);std::ostringstream s;s<<"hardware_version=1\n";
 if(p.profile)s<<"profile="<<static_cast<unsigned>(*p.profile)<<'\n';
 if(p.fans)s<<"fans="<<static_cast<unsigned>(p.fans->mode)<<','<<p.fans->cpu_percent<<','<<p.fans->gpu_percent<<'\n';
 for(auto& l:p.lights)s<<"light="<<static_cast<unsigned>(l.target)<<','<<l.mask<<','<<static_cast<unsigned>(l.effect)<<','<<l.brightness<<','<<l.speed<<','<<l.direction<<','<<unsigned(l.color.r)<<','<<unsigned(l.color.g)<<','<<unsigned(l.color.b)<<'\n';
 for(size_t i=0;i<p.rgb_brightness.size();++i)if(p.rgb_brightness[i])s<<"rgb_brightness="<<i<<','<<*p.rgb_brightness[i]<<'\n';
 if(p.keyboard_timeout)s<<"keyboard_timeout="<<*p.keyboard_timeout<<'\n';
 if(p.battery_limit)s<<"battery_limit="<<*p.battery_limit<<'\n';
 if(p.usb)s<<"usb="<<p.usb->enabled<<','<<p.usb->cutoff<<'\n';
 if(p.overdrive)s<<"overdrive="<<*p.overdrive<<'\n';
 if(p.mux)s<<"mux="<<static_cast<unsigned>(*p.mux)<<'\n';return s.str();
}
HardwarePreferences decode_hardware_preferences(std::string_view text){
 if(text.size()>4096)throw std::runtime_error("Hardware preferences too large");HardwarePreferences p;bool version=false;
 while(!text.empty()){auto end=text.find('\n');auto line=text.substr(0,end);text=end==std::string_view::npos?std::string_view{}:text.substr(end+1);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);if(line.empty())continue;
 auto eq=line.find('=');if(eq==std::string_view::npos)throw std::runtime_error("Invalid hardware preference");auto k=line.substr(0,eq),v=line.substr(eq+1);
 if(k=="hardware_version"&&!version&&v=="1")version=true;
 else if(k=="profile"&&!p.profile){auto n=numbers(v,1)[0];if(n>4)throw std::runtime_error("Profile");p.profile=static_cast<Profile>(n);}
 else if(k=="fans"&&!p.fans){auto n=numbers(v,3);if(n[0]>6)throw std::runtime_error("Fan mode");p.fans=FanPreference{static_cast<FanPreferenceMode>(n[0]),n[1],n[2]};}
 else if(k=="light"&&p.lights.size()<6){auto n=numbers(v,9);if(n[0]>255||n[2]>255||n[6]>255||n[7]>255||n[8]>255)throw std::runtime_error("LED byte out of range");p.lights.push_back({static_cast<LedTarget>(n[0]),n[1],static_cast<LedEffect>(n[2]),n[3],n[4],n[5],{static_cast<uint8_t>(n[6]),static_cast<uint8_t>(n[7]),static_cast<uint8_t>(n[8])}});}
 else if(k=="rgb_brightness"){auto n=numbers(v,2);if(n[0]>=p.rgb_brightness.size()||n[1]>100||p.rgb_brightness[n[0]])throw std::runtime_error("Invalid or duplicate RGB brightness");p.rgb_brightness[n[0]]=n[1];}
 else if(k=="keyboard_timeout"&&!p.keyboard_timeout)p.keyboard_timeout=numbers(v,1)[0];
 else if(k=="battery_limit"&&!p.battery_limit)p.battery_limit=boolean(numbers(v,1)[0]);
 else if(k=="overdrive"&&!p.overdrive)p.overdrive=boolean(numbers(v,1)[0]);
 else if(k=="usb"&&!p.usb){auto n=numbers(v,2);p.usb=UsbCharge{boolean(n[0]),n[1]};}
 else if(k=="mux"&&!p.mux){auto n=numbers(v,1)[0];if(n<1||n>3)throw std::runtime_error("MUX");p.mux=static_cast<MuxMode>(n);}
 else throw std::runtime_error("Unknown or duplicate hardware preference");
 }if(!version)throw std::runtime_error("Unknown hardware preference version");valid_hardware(p);return p;
}
HardwarePreferences load_hardware_preferences(const std::filesystem::path& path){if(!std::filesystem::exists(path))return {};std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("Cannot open hardware preferences");std::array<char,4097> data{};in.read(data.data(),data.size());if(in.bad()||in.gcount()>4096)throw std::runtime_error("Cannot read hardware preferences");return decode_hardware_preferences(std::string_view(data.data(),static_cast<size_t>(in.gcount())));}
void save_hardware_preferences(const std::filesystem::path& path,const HardwarePreferences& p){auto content=encode_hardware_preferences(p);auto tmp=path;tmp+=L".tmp";try{{std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out<<content;out.close();if(!out)throw std::runtime_error("Cannot save hardware preferences");}
#ifdef _WIN32
 if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot replace hardware preferences");
#else
 std::filesystem::rename(tmp,path);
#endif
 }catch(...){std::error_code ec;std::filesystem::remove(tmp,ec);throw;}}
}
