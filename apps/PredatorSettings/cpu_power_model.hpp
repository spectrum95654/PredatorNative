#pragma once
#include <array>
#include <optional>
#include <string_view>
namespace cpu_power_model {
constexpr std::optional<unsigned> percent_text(std::wstring_view s) noexcept {
 if(s.empty()||s.size()>3)return {};
 unsigned n=0;for(auto c:s){if(c<L'0'||c>L'9')return {};n=n*10+static_cast<unsigned>(c-L'0');}
 if(n>100)return {};
 return n;
}
template<class T> constexpr bool valid(const std::array<std::optional<T>,4>& before,const std::array<std::optional<T>,4>& desired){
 if(!before[0]||!before[1]||!desired[0]||!desired[1]||!*desired[1]||*desired[0]>*desired[1])return false;
 for(unsigned i=0;i<4;++i)if(before[i].has_value()!=desired[i].has_value()||(desired[i]&&*desired[i]>(i==3?6u:100u)))return false;
 return true;
}
template<class T> constexpr std::array<unsigned,4> order(const std::array<std::optional<T>,4>& before,const std::array<std::optional<T>,4>& desired){return *desired[0]>*before[1]?std::array<unsigned,4>{1,0,2,3}:std::array<unsigned,4>{0,1,2,3};}
}
