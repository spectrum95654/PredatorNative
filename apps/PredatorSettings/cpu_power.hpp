#pragma once
#include <windows.h>
#include <powrprof.h>
#include <array>
#include <optional>
#include "cpu_power_model.hpp"
namespace cpu_power {
inline constexpr GUID subgroup={0x54533251,0x82be,0x4824,{0x96,0xc1,0x47,0xb6,0x0b,0x74,0x0d,0x00}};
inline constexpr std::array<GUID,4> ids{{
 {0x893dee8e,0x2bef,0x41e0,{0x89,0xc6,0xb5,0x5d,0x09,0x29,0x96,0x4c}},
 {0xbc5038f7,0x23e0,0x4960,{0x96,0xda,0x33,0xab,0xaf,0x59,0x35,0xec}},
 {0x36687f9e,0xe3a5,0x4dbf,{0xb1,0xdc,0x15,0xeb,0x38,0x1c,0x68,0x63}},
 {0xbe337238,0x0d82,0x4146,{0xa9,0x60,0x4f,0x37,0x49,0xd4,0x70,0xc7}}
}};
using Values=std::array<std::optional<DWORD>,4>;
struct State{GUID scheme{};bool valid=false;Values values{};};
inline GUID setting(unsigned i,bool class1){auto id=ids[i];if(class1&&i<3)++id.Data4[7];return id;}
inline State read(bool ac,bool class1){State s;GUID* p=nullptr;if(PowerGetActiveScheme(nullptr,&p)!=ERROR_SUCCESS||!p)return s;s.scheme=*p;LocalFree(p);s.valid=true;
 for(unsigned i=0;i<ids.size();++i){DWORD v=0;auto id=setting(i,class1);auto rc=ac?PowerReadACValueIndex(nullptr,&s.scheme,&subgroup,&id,&v):PowerReadDCValueIndex(nullptr,&s.scheme,&subgroup,&id,&v);if(rc==ERROR_SUCCESS&&v<=(i==3?6u:100u))s.values[i]=v;}return s;}
inline bool same(const GUID& a,const GUID& b){return InlineIsEqualGUID(a,b)!=FALSE;}
inline bool write(bool ac,bool class1,const State& expected,const Values& desired){auto before=read(ac,class1);if(!before.valid||!expected.valid||!same(before.scheme,expected.scheme)||before.values!=expected.values)return false;
 if(!cpu_power_model::valid(before.values,desired))return false;
 auto put=[&](unsigned i,DWORD v){auto id=setting(i,class1);return (ac?PowerWriteACValueIndex(nullptr,&before.scheme,&subgroup,&id,v):PowerWriteDCValueIndex(nullptr,&before.scheme,&subgroup,&id,v))==ERROR_SUCCESS;};
 std::array<unsigned,4> changed{};unsigned n=0;bool ok=true;
 // Write the bounds in an order that never leaves min > max.
 auto order=cpu_power_model::order(before.values,desired);
 for(auto i:order)if(desired[i]!=before.values[i]){if(!put(i,*desired[i])){ok=false;break;}changed[n++]=i;}
 if(!n&&ok)return true;
 auto active=read(ac,class1);if(!active.valid||!same(active.scheme,before.scheme))ok=false;
 if(ok)ok=PowerSetActiveScheme(nullptr,&before.scheme)==ERROR_SUCCESS;
 if(ok){auto check=read(ac,class1);ok=check.valid&&same(check.scheme,before.scheme)&&check.values==desired;}
 if(!ok){while(n){auto i=changed[--n];put(i,*before.values[i]);}auto current=read(ac,class1);if(current.valid&&same(current.scheme,before.scheme))PowerSetActiveScheme(nullptr,&before.scheme);}
 return ok;
}
}
