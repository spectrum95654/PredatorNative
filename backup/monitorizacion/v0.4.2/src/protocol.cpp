#include "predator/protocol.hpp"
#include "predator/profile_cycle.hpp"
#include <regex>
#include <sstream>
#include <iomanip>
#include <stdexcept>
namespace predator {
Report profile_read(){ Report r{}; r[0]=0xa0;r[2]=0xa0;r[3]=1;r[5]=2;return r; }
Report profile_write(Profile p){ if(static_cast<unsigned>(p)>4) throw std::invalid_argument("profile"); auto r=profile_read();r[5]=1;r[6]=static_cast<uint8_t>(p);return r; }
std::optional<Profile> parse_profile(const Report& r){if(r[0]!=0xa0||r[1]!=0||r[2]!=0xe0||r[3]!=1||r[4]!=0||r[5]>4)return {};return static_cast<Profile>(r[5]);}
const wchar_t* profile_name(Profile p){ static const wchar_t* n[]={L"Turbo",L"Rendimiento",L"Equilibrado",L"Silencioso",L"Eco"};auto i=static_cast<unsigned>(p);return i<5?n[i]:L"N/D"; }
bool profile_allowed(Profile p,uint8_t ac,uint8_t b){return profile_write_allowed(p,ac,ac,b);}
std::optional<uint16_t> sensor_value(uint64_t raw,bool temp){if(raw&255)return {};auto v=static_cast<uint16_t>((raw>>8)&65535);if(temp&&v==0)return {};return v;}
std::optional<EngineKey> parse_engine(std::wstring_view name){ static const std::wregex re(L"^pid_[0-9]+_luid_0x([0-9a-f]{1,8})_0x([0-9a-f]{1,8})_phys_([0-9]+)_eng_([0-9]+)_engtype_(.*)$",std::regex::icase);std::wstring s(name);std::wsmatch m;if(!std::regex_match(s,m,re))return {};try{auto num=[&](int i,int base){auto v=std::stoull(m[i].str(),nullptr,base);if(v>0xffffffffULL)throw std::out_of_range("engine");return static_cast<uint32_t>(v);};return EngineKey{num(1,16),num(2,16),num(3,10),num(4,10),m[5].length()?m[5].str():L"SinTipo"};}catch(...){return {};}}
std::wstring luid_name(uint32_t h,uint32_t l){std::wostringstream s;s<<L"luid_0x"<<std::hex<<std::setfill(L'0')<<std::setw(8)<<h<<L"_0x"<<std::setw(8)<<l;return s.str();}
}
