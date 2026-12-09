#include "historical_wddm.hpp"
#include <regex>
#include <sstream>
#include <iomanip>
#include <stdexcept>
namespace predator {
std::optional<EngineKey> parse_engine(std::wstring_view name){ static const std::wregex re(L"^pid_[0-9]+_luid_0x([0-9a-f]{1,8})_0x([0-9a-f]{1,8})_phys_([0-9]+)_eng_([0-9]+)_engtype_(.*)$",std::regex::icase);std::wstring s(name);std::wsmatch m;if(!std::regex_match(s,m,re))return {};try{auto num=[&](int i,int base){auto v=std::stoull(m[i].str(),nullptr,base);if(v>0xffffffffULL)throw std::out_of_range("engine");return static_cast<uint32_t>(v);};return EngineKey{num(1,16),num(2,16),num(3,10),num(4,10),m[5].length()?m[5].str():L"SinTipo"};}catch(...){return {};}}
std::wstring luid_name(uint32_t h,uint32_t l){std::wostringstream s;s<<L"luid_0x"<<std::hex<<std::setfill(L'0')<<std::setw(8)<<h<<L"_0x"<<std::setw(8)<<l;return s.str();}
}
