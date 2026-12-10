#pragma once
#include "predator/config_protocol.hpp"
#include <optional>
#include <stdexcept>
namespace predator::settings {
enum class Field : unsigned { Mux, Battery, Usb, Overdrive, PostAnimation };
constexpr unsigned count=5;
inline constexpr unsigned cooling_interval_ms(int index) noexcept {return index==0?1000u:2000u;}
// UI-thread-only coalescing: one refresh after any burst, only when visible and idle.
struct BatteryRefresh {
 bool pending=false;
 void request(bool visible) noexcept {if(visible)pending=true;}
 void cancel() noexcept {pending=false;}
 bool take(bool visible,bool available,bool busy,bool closing) noexcept {
  if(!visible||closing){cancel();return false;}
  if(!pending||!available||busy)return false;
  pending=false;return true;
 }
};
// Logical client geometry at 96 DPI. Combo dropdown lists are not part of the closed page height.
namespace layout {
inline constexpr int width=520, panel_top=131, margin=14, rgb_offset=60;
inline constexpr int battery_limit_y=116,overdrive_y=151,timer_y=186,post_y=221,cooling_interval_y=256,battery_header_y=291,battery_header_height=30;
inline constexpr int telemetry_top=335, telemetry_step=22, telemetry_height=20,telemetry_count=13;
inline constexpr int collapsed_panel_height=battery_header_y+battery_header_height+margin;
inline constexpr int expanded_panel_height=telemetry_top+(telemetry_count-1)*telemetry_step+telemetry_height+margin;
constexpr int panel_height(bool expanded) noexcept {return expanded?expanded_panel_height:collapsed_panel_height;}
constexpr int rgb_height(bool static_effect,bool wave) noexcept {return (static_effect?362:wave?338:259)+margin+rgb_offset;}
constexpr int client_height(bool system,bool static_effect=false,bool wave=false,bool expanded=false) noexcept {return system?panel_top+panel_height(expanded):rgb_height(static_effect,wave);}
}

constexpr bool valid(Field f,int i) noexcept {
 switch(f){case Field::Mux:return i>=0&&i<3;case Field::Battery:case Field::Overdrive:case Field::PostAnimation:return i>=0&&i<2;case Field::Usb:return i>=0&&i<4;}return false;
}
inline MuxMode mux_mode(int i){if(!valid(Field::Mux,i))throw std::invalid_argument("MUX selection");return static_cast<MuxMode>(i+1);}
inline int mux_index(MuxMode m){const int i=static_cast<int>(m)-1;if(!valid(Field::Mux,i))throw std::runtime_error("Unknown MUX state");return i;}
inline UsbCharge usb_mode(int i){if(!valid(Field::Usb,i))throw std::invalid_argument("USB selection");return {i!=0,i?static_cast<unsigned>(i*10):30u};}
inline int usb_index(UsbCharge s){if(s.cutoff!=10&&s.cutoff!=20&&s.cutoff!=30)throw std::runtime_error("Unknown USB cutoff");return s.enabled?static_cast<int>(s.cutoff/10):0;}
constexpr bool can_apply(Field f,std::optional<int> observed,int requested,bool busy,bool writable) noexcept {
 return !busy&&writable&&observed.has_value()&&valid(f,*observed)&&valid(f,requested)&&*observed!=requested;
}
}
