#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <limits>
namespace temperature_history {
inline constexpr std::size_t capacity=902;
inline constexpr std::array<unsigned,4> ranges{1,5,10,15};
struct Sample {std::uint64_t tick=0;unsigned value=0;};
struct Series {
 std::array<std::uint32_t,capacity> ticks{};std::array<std::uint16_t,capacity> values{};std::uint64_t origin=0;std::size_t head=0,count=0;
 Sample at(std::size_t i)const noexcept{auto index=(head+capacity-count+i)%capacity;return {origin+ticks[index],values[index]};}
 void add(std::uint64_t tick,unsigned value)noexcept{
  if(count&&tick<at(count-1).tick)return;
  if(value>65535u)value=0;
  if(count&&tick==at(count-1).tick){values[(head+capacity-1)%capacity]=static_cast<std::uint16_t>(value);return;}
  if(!count||tick-origin>(std::numeric_limits<std::uint32_t>::max)()){head=count=0;origin=tick;}
  ticks[head]=static_cast<std::uint32_t>(tick-origin);values[head]=static_cast<std::uint16_t>(value);head=(head+1)%capacity;if(count<capacity)++count;
 }
};
struct History {
 std::array<Series,3> channels{};unsigned range=5;
 void add(unsigned channel,std::uint64_t tick,unsigned v)noexcept{if(channel<3)channels[channel].add(tick,v);}
 bool gap(std::uint64_t tick)noexcept{bool changed=false;for(auto& s:channels)if(s.count&&s.at(s.count-1).value&&tick>=s.at(s.count-1).tick){s.add(tick,0);changed=true;}return changed;}
};
}
