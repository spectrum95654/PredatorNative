#pragma once
// Read-only SMBIOS decoding. No Windows headers: exercised by portable tests.
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <optional>
#include <utility>
namespace hardware_info {
using Bytes=std::vector<std::uint8_t>;
using Rows=std::vector<std::pair<std::wstring,std::wstring>>;
inline constexpr const wchar_t* unavailable=L"No disponible";
struct Record {
 Bytes data; std::vector<std::wstring> strings;
 unsigned type() const {return data[0];}
 std::optional<unsigned> byte(std::size_t o)const{if(o>=data.size())return {};return data[o];}
 std::optional<unsigned> word(std::size_t o)const{if(o>=data.size()||data.size()-o<2)return {};return unsigned(data[o])|(unsigned(data[o+1])<<8);}
 std::optional<std::uint32_t> dword(std::size_t o)const{if(o>=data.size()||data.size()-o<4)return {};return std::uint32_t(data[o])|(std::uint32_t(data[o+1])<<8)|(std::uint32_t(data[o+2])<<16)|(std::uint32_t(data[o+3])<<24);}
 std::wstring text(std::size_t o)const{auto i=byte(o);if(!i||!*i||*i>strings.size())return unavailable;const auto& s=strings[*i-1];auto a=s.find_first_not_of(L" \t"),b=s.find_last_not_of(L" \t");return a==std::wstring::npos?unavailable:s.substr(a,b-a+1);}
};
struct Smbios {unsigned major=0,minor=0;std::vector<Record> records;bool valid=false;const Record* first(unsigned type)const{for(const auto& r:records)if(r.type()==type)return &r;return nullptr;}};
inline Smbios parse_smbios(const Bytes& raw){
 Smbios result;if(raw.size()<8)return result;
 const std::size_t len=std::uint32_t(raw[4])|(std::uint32_t(raw[5])<<8)|(std::uint32_t(raw[6])<<16)|(std::uint32_t(raw[7])<<24);
 if(!len||len>raw.size()-8)return result;
 result.major=raw[1];result.minor=raw[2];const auto end=8+len;std::size_t pos=8;
 while(pos<end){
  if(end-pos<4)return {};const std::size_t n=raw[pos+1];if(n<4||n>end-pos)return {};
  Record r;r.data.assign(raw.begin()+pos,raw.begin()+pos+n);auto p=pos+n;bool terminated=false;
  while(p<end){
   if(end-p>=2&&raw[p]==0&&raw[p+1]==0){p+=2;terminated=true;break;}
   if(raw[p]==0)return {};
   std::wstring s;while(p<end&&raw[p]){auto b=raw[p++];s+=b>=32&&b<127?static_cast<wchar_t>(b):L'?';}
   if(p==end)return {};r.strings.push_back(std::move(s));++p;
   if(p<end&&raw[p]==0){++p;terminated=true;break;}
  }
  if(!terminated)return {};const bool last=r.type()==127;result.records.push_back(std::move(r));pos=p;
  if(last)break;
 }
 result.valid=true;return result;
}
inline std::optional<std::uint64_t> memory_bytes(const Record& r){
 auto v=r.word(0x0c);if(!v||*v==0xffff)return {};if(*v==0x7fff){auto ext=r.dword(0x1c);if(!ext||!*ext||(*ext&0x80000000u))return {};return std::uint64_t(*ext)<<20;}
 return std::uint64_t(*v&0x7fff)<<((*v&0x8000)?10:20);
}
inline std::optional<unsigned> memory_speed(const Record& r,bool configured){auto v=r.word(configured?0x20:0x15);if(!v||!*v)return {};if(*v==0xffff){auto ex=r.dword(configured?0x58:0x54);if(!ex||!*ex||(*ex&0x80000000u))return {};return *ex;}return v;}
inline std::wstring memory_type(const Record& r){switch(r.byte(0x12).value_or(0)){case 0x18:return L"DDR3";case 0x1a:return L"DDR4";case 0x22:return L"DDR5";case 0x1e:return L"LPDDR4";case 0x23:return L"LPDDR5";default:return unavailable;}}
inline std::wstring version(unsigned a,unsigned b){return std::to_wstring(a)+L"."+std::to_wstring(b);}
inline std::wstring ec_version(const Record& r){auto a=r.byte(0x16),b=r.byte(0x17);return a&&b&&*a!=255&&*b!=255?version(*a,*b):unavailable;}
inline std::wstring copy_rows(const Rows& rows){std::wstring s;for(const auto& r:rows)s+=r.first+L": "+r.second+L"\r\n";return s;}
}
