#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
namespace thermal_model {
inline constexpr std::array<unsigned,6> temperatures{30,40,50,60,70,80};
using Curve=std::array<unsigned,temperatures.size()>;
struct Profile {std::string name;unsigned minutes=5;Curve cpu{40,45,55,70,85,100},gpu{40,45,55,70,85,100};};
struct Settings {unsigned selected=0;std::array<Profile,8> slots{};Settings(){for(unsigned i=0;i<slots.size();++i)slots[i].name="Perfil "+std::to_string(i+1);}};
// A real controller is not admitted until safe EC arbitration and recovery are validated.
inline constexpr bool hardware_validated=false;
constexpr bool cooling_allowed(bool thermal_active) noexcept{return !thermal_active;}
inline bool valid_name(std::string_view s){return !s.empty()&&s.size()<=128&&std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127||c=='|';});}
inline bool valid_curve(const Curve& c){return c.back()<=100&&std::is_sorted(c.begin(),c.end());}
inline bool valid(const Profile& p){return valid_name(p.name)&&p.minutes>=1&&p.minutes<=10&&valid_curve(p.cpu)&&valid_curve(p.gpu);}
inline void move_point(Curve& c,unsigned i,unsigned v){if(i>=c.size())throw std::invalid_argument("Curve point");c[i]=std::clamp(v,i?c[i-1]:0u,i+1<c.size()?c[i+1]:100u);}
inline unsigned interpolate(const Curve& c,unsigned temp){if(temp<=temperatures.front())return c.front();if(temp>=temperatures.back())return c.back();for(unsigned i=1;i<c.size();++i)if(temp<=temperatures[i])return c[i-1]+((c[i]-c[i-1])*(temp-temperatures[i-1])+5)/10;return c.back();}
inline unsigned number(std::string_view s){unsigned v=0;auto r=std::from_chars(s.data(),s.data()+s.size(),v);if(r.ec!=std::errc{}||r.ptr!=s.data()+s.size())throw std::runtime_error("Thermal number");return v;}
inline std::string_view take(std::string_view& s,char sep){auto pos=s.find(sep);if(pos==s.npos)throw std::runtime_error("Thermal separator");auto result=s.substr(0,pos);s.remove_prefix(pos+1);return result;}
inline std::string encode_curve(const Curve& c){std::string s;for(auto v:c){if(!s.empty())s+=',';s+=std::to_string(v);}return s;}
inline Curve decode_curve(std::string_view s){Curve c{};for(unsigned i=0;i<c.size();++i)c[i]=number(i+1<c.size()?take(s,','):s);if(!valid_curve(c))throw std::runtime_error("Thermal curve");return c;}
inline std::string encode(const Settings& s){if(s.selected>=s.slots.size())throw std::runtime_error("Thermal slot");std::string out="Selected="+std::to_string(s.selected)+"\n";for(unsigned i=0;i<s.slots.size();++i){const auto& p=s.slots[i];if(!valid(p))throw std::runtime_error("Thermal profile");out+="Slot"+std::to_string(i+1)+"="+std::to_string(p.minutes)+"|"+p.name+"|"+encode_curve(p.cpu)+"|"+encode_curve(p.gpu)+"\n";}return out;}
inline Settings decode(std::string_view s){Settings out;unsigned seen=0;while(!s.empty()){auto line=take(s,'\n');auto key=take(line,'=');if(key=="Selected"){if(seen&1)throw std::runtime_error("Duplicate thermal selection");seen|=1;out.selected=number(line);if(out.selected>=8)throw std::runtime_error("Thermal slot");continue;}if(key.size()!=5||key.substr(0,4)!="Slot"||key[4]<'1'||key[4]>'8')throw std::runtime_error("Thermal key");unsigned i=static_cast<unsigned>(key[4]-'1'),bit=2u<<i;if(seen&bit)throw std::runtime_error("Duplicate thermal slot");seen|=bit;Profile p;p.minutes=number(take(line,'|'));p.name=std::string(take(line,'|'));p.cpu=decode_curve(take(line,'|'));p.gpu=decode_curve(line);if(!valid(p))throw std::runtime_error("Thermal profile");out.slots[i]=std::move(p);}if(seen!=511)throw std::runtime_error("Missing thermal settings");return out;}
}
