#pragma once
#include "predator/config_protocol.hpp"
#include <optional>
#include <stdexcept>
namespace predator::settings {
enum class Field : unsigned { Mux, Battery, Usb, Overdrive };
constexpr unsigned count=4;
constexpr bool valid(Field f,int i) noexcept {
 switch(f){case Field::Mux:return i>=0&&i<3;case Field::Battery:case Field::Overdrive:return i>=0&&i<2;case Field::Usb:return i>=0&&i<4;}return false;
}
inline MuxMode mux_mode(int i){if(!valid(Field::Mux,i))throw std::invalid_argument("MUX selection");return static_cast<MuxMode>(i+1);}
inline int mux_index(MuxMode m){const int i=static_cast<int>(m)-1;if(!valid(Field::Mux,i))throw std::runtime_error("Unknown MUX state");return i;}
inline UsbCharge usb_mode(int i){if(!valid(Field::Usb,i))throw std::invalid_argument("USB selection");return {i!=0,i?static_cast<unsigned>(i*10):30u};}
inline int usb_index(UsbCharge s){if(s.cutoff!=10&&s.cutoff!=20&&s.cutoff!=30)throw std::runtime_error("Unknown USB cutoff");return s.enabled?static_cast<int>(s.cutoff/10):0;}
constexpr bool can_apply(Field f,std::optional<int> observed,int requested,bool busy,bool writable) noexcept {
 return !busy&&writable&&observed.has_value()&&valid(f,*observed)&&valid(f,requested)&&*observed!=requested;
}
}
