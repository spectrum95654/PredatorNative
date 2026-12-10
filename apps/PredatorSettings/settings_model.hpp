#pragma once
#include "predator/config_protocol.hpp"
#include <optional>
#include <stdexcept>
namespace predator::settings {
enum class Field : unsigned { Mux, Battery, Usb, Overdrive, PostAnimation };
constexpr unsigned count=5;
// Logical client geometry at 96 DPI. Combo dropdown lists are not part of the closed page height.
namespace layout {
inline constexpr int width=520, panel_top=105, margin=14;
inline constexpr int post_y=221, telemetry_top=257, telemetry_step=25, telemetry_height=20;
inline constexpr int panel_height=telemetry_top+2*telemetry_step+telemetry_height+margin;
constexpr int rgb_height(bool static_effect,bool wave) noexcept {return (static_effect?362:wave?338:259)+margin;}
constexpr int client_height(bool system,bool static_effect=false,bool wave=false) noexcept {return system?panel_top+panel_height:rgb_height(static_effect,wave);}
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
