#include "rgb_preferences.hpp"
#include <stdexcept>
#include <fstream>
#include <sstream>
#include <charconv>
#ifdef _WIN32
#include <windows.h>
#endif
namespace rgb {
std::optional<LedColor> parse_hex_color(std::wstring_view text) noexcept {
 if(text.size()!=6)return {};
 unsigned value=0;
 for(wchar_t c:text){unsigned digit;
  if(c>=L'0'&&c<=L'9')digit=static_cast<unsigned>(c-L'0');
  else if(c>=L'A'&&c<=L'F')digit=static_cast<unsigned>(c-L'A'+10);
  else if(c>=L'a'&&c<=L'f')digit=static_cast<unsigned>(c-L'a'+10);
  else return {};
  value=(value<<4)|digit;
 }
 return LedColor{static_cast<std::uint8_t>(value>>16),static_cast<std::uint8_t>(value>>8),static_cast<std::uint8_t>(value)};
}
std::optional<unsigned> parse_slider_value(std::wstring_view text,unsigned lo,unsigned hi) noexcept {
 if(text.empty()||text.size()>3||lo>hi)return {};
 unsigned value=0;for(wchar_t c:text){if(c<L'0'||c>L'9')return {};value=value*10+static_cast<unsigned>(c-L'0');}
 if(value<lo||value>hi)return {};return value;
}
size_t mode_index(LedEffect e){for(size_t i=0;i<effects.size();++i)if(e==effects[i])return i;throw std::invalid_argument("Unsupported RGB mode");}
Mode default_mode(LedTarget t,LedEffect e){Mode m;m.effect=e;m.brightness=t==LedTarget::Button?100u:50u;m.speed=has_speed(e)?3u:0u;for(auto& c:m.colors)c={255,255,255};return m;}
std::vector<LedSettings> reports(LedTarget t,const Mode& m){
 mode_index(m.effect);if(t!=LedTarget::Keyboard&&t!=LedTarget::Button&&t!=LedTarget::Lid)throw std::invalid_argument("RGB target");
 const unsigned count=t==LedTarget::Keyboard&&m.effect==LedEffect::Direct?4u:1u;
 std::vector<LedSettings> out;out.reserve(count);
 for(unsigned i=0;i<count;++i){LedSettings l{t,t==LedTarget::Keyboard?(count==4?1u<<i:15u):1u,m.effect,m.brightness,m.speed,m.direction,color_count(t,m.effect)?m.colors[i]:(m.effect==LedEffect::Wave||m.effect==LedEffect::Shifting||m.effect==LedEffect::Zoom||m.effect==LedEffect::Meteor||m.effect==LedEffect::Twinkling)?LedColor{0,174,199}:LedColor{0,0,0}};led_effect(l);out.push_back(l);}return out;
}
std::vector<LedSettings> active_reports(const Preferences& p){std::vector<LedSettings> out;for(size_t i=0;i<p.devices.size();++i){const auto& d=p.devices[i];if(!d.active)continue;const auto& m=d.modes[mode_index(*d.active)];if(!m||m->effect!=*d.active)throw std::invalid_argument("Missing active RGB mode");auto batch=reports(target_at(i),*m);out.insert(out.end(),batch.begin(),batch.end());}return out;}
Mode remembered(const Preferences& p,LedTarget t,LedEffect e){return p.devices[target_index(t)].modes[mode_index(e)].value_or(default_mode(t,e));}
void remember(Preferences& p,LedTarget t,const Mode& m,bool activate){(void)reports(t,m);auto clean=m;for(unsigned i=color_count(t,m.effect);i<clean.colors.size();++i)clean.colors[i]={0,0,0};auto& d=p.devices[target_index(t)];d.modes[mode_index(m.effect)]=clean;if(activate)d.active=m.effect;}
bool same_target(const Preferences& p,LedTarget t,const Mode& m){const auto& d=p.devices[target_index(t)];if(!d.active||*d.active!=m.effect)return false;auto a=reports(t,remembered(p,t,*d.active)),b=reports(t,m);if(a.size()!=b.size())return false;for(size_t i=0;i<a.size();++i)if(led_effect(a[i])!=led_effect(b[i]))return false;return true;}
std::string encode(const Preferences& p){
 (void)active_reports(p);std::ostringstream out;out<<"rgb_version=2\n";
 for(size_t i=0;i<p.devices.size();++i){const auto& d=p.devices[i];for(size_t j=0;j<d.modes.size();++j){if(!d.modes[j])continue;const auto& m=*d.modes[j];if(mode_index(m.effect)!=j)throw std::invalid_argument("Wrong RGB slot");(void)reports(target_at(i),m);out<<"mode="<<i<<','<<static_cast<unsigned>(m.effect)<<','<<m.brightness<<','<<m.speed<<','<<m.direction;for(auto c:m.colors)out<<','<<unsigned(c.r)<<','<<unsigned(c.g)<<','<<unsigned(c.b);out<<'\n';}if(d.active)out<<"active="<<i<<','<<static_cast<unsigned>(*d.active)<<'\n';}return out.str();
}
namespace {
std::vector<unsigned> numbers(std::string_view s,size_t count){std::vector<unsigned> out;while(true){auto comma=s.find(',');auto v=s.substr(0,comma);unsigned n=0;auto r=std::from_chars(v.data(),v.data()+v.size(),n);if(v.empty()||r.ec!=std::errc{}||r.ptr!=v.data()+v.size()||out.size()>=count)throw std::runtime_error("Invalid RGB number");out.push_back(n);if(comma==s.npos)break;s.remove_prefix(comma+1);}if(out.size()!=count)throw std::runtime_error("Invalid RGB arity");return out;}
}
Preferences decode(std::string_view s){
 if(s.size()>8192)throw std::runtime_error("RGB preferences too large");Preferences p;bool version=false;
 while(!s.empty()){auto end=s.find('\n');auto line=s.substr(0,end);s=end==s.npos?std::string_view{}:s.substr(end+1);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);if(line.empty())continue;
  if(!version){if(line!="rgb_version=2")throw std::runtime_error("Unknown RGB preferences version");version=true;continue;}
  auto eq=line.find('=');if(eq==line.npos)throw std::runtime_error("Invalid RGB preference");auto key=line.substr(0,eq),value=line.substr(eq+1);
  if(key=="mode"){auto n=numbers(value,17);if(n[0]>=3||n[1]>255)throw std::runtime_error("Invalid RGB mode");auto e=static_cast<LedEffect>(n[1]);auto j=mode_index(e);if(p.devices[n[0]].modes[j])throw std::runtime_error("Duplicate RGB mode");Mode m;m.effect=e;m.brightness=n[2];m.speed=n[3];m.direction=n[4];for(unsigned i=0;i<4;++i){auto k=5+i*3;if(n[k]>255||n[k+1]>255||n[k+2]>255)throw std::runtime_error("Invalid RGB color");m.colors[i]={static_cast<uint8_t>(n[k]),static_cast<uint8_t>(n[k+1]),static_cast<uint8_t>(n[k+2])};}remember(p,target_at(n[0]),m,false);}
  else if(key=="active"){auto n=numbers(value,2);if(n[0]>=3||n[1]>255||p.devices[n[0]].active)throw std::runtime_error("Invalid or duplicate RGB active mode");auto e=static_cast<LedEffect>(n[1]);mode_index(e);p.devices[n[0]].active=e;}
  else throw std::runtime_error("Unknown RGB preference");
 }if(!version)throw std::runtime_error("Missing RGB version");(void)active_reports(p);return p;
}
Preferences load_rgb_preferences(const std::filesystem::path& path){if(!std::filesystem::exists(path))return {};std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("Cannot open RGB preferences");std::array<char,8193> data{};in.read(data.data(),data.size());if(in.bad()||in.gcount()>8192)throw std::runtime_error("Cannot read RGB preferences");std::string_view s(data.data(),static_cast<size_t>(in.gcount()));if(s=="hardware_version=1"||s.substr(0,19)=="hardware_version=1\n"||s.substr(0,20)=="hardware_version=1\r\n")return {};return decode(s);}
bool preferences_changed(const Preferences& a,const Preferences& b){return encode(a)!=encode(b);}
bool save_rgb_on_close(const std::filesystem::path& path,const Preferences& initial,const Preferences& applied){if(!preferences_changed(initial,applied))return false;auto content=encode(applied);if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path());auto tmp=path;tmp+=L".tmp";try{{std::ofstream f(tmp,std::ios::binary|std::ios::trunc);f<<content;f.close();if(!f)throw std::runtime_error("Cannot save RGB preferences");}
#ifdef _WIN32
 if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot replace RGB preferences");
#else
 std::filesystem::rename(tmp,path);
#endif
 }catch(...){std::error_code ec;std::filesystem::remove(tmp,ec);throw;}return true;}
}
