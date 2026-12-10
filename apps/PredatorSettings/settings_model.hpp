#pragma once
#include "predator/config_protocol.hpp"
#include "predator/battery.hpp"
#include <optional>
#include <stdexcept>
namespace predator::settings {
enum class Field : unsigned { Mux, Battery, Usb, Overdrive, PostAnimation };
constexpr unsigned count=5;
inline constexpr unsigned cooling_interval_ms() noexcept {return 1000u;}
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
// Deliberately local state machine: no WMI, no battery writes, no timers.
enum class CalibrationSimulation { Idle, Running, Completed, Cancelled };
struct CalibrationPreview {
 CalibrationSimulation state=CalibrationSimulation::Idle;
 constexpr bool can_start(CalibrationStatus observed) const noexcept {return observed==CalibrationStatus::Inactive&&state!=CalibrationSimulation::Running;}
 constexpr bool start(CalibrationStatus observed) noexcept {if(!can_start(observed))return false;state=CalibrationSimulation::Running;return true;}
 constexpr bool finish(bool cancelled) noexcept {if(state!=CalibrationSimulation::Running)return false;state=cancelled?CalibrationSimulation::Cancelled:CalibrationSimulation::Completed;return true;}
};
// Logical client geometry at 96 DPI. Combo dropdown lists are not part of the closed page height.
namespace layout {
inline constexpr int width=520, panel_top=131, margin=14, rgb_offset=60;
inline constexpr int battery_limit_y=116,overdrive_y=151,timer_y=186,post_y=221,battery_header_y=256,battery_header_height=30;
inline constexpr int telemetry_top=300, telemetry_step=22, telemetry_height=20,telemetry_count=14;
inline constexpr int collapsed_panel_height=battery_header_y+battery_header_height+margin;
inline constexpr int simulation_y=telemetry_top+telemetry_count*telemetry_step+4;
inline constexpr int simulation_buttons_y=simulation_y+24;
inline constexpr int expanded_panel_height=simulation_buttons_y+28+margin;
constexpr int panel_height(bool expanded) noexcept {return expanded?expanded_panel_height:collapsed_panel_height;}
// All RGB coordinates below are absolute logical client coordinates. The same
// model drives placement and window height; hidden rows never reserve space.
struct RgbLayout {
 int effect_label=169,effect=189,speed_label=221,speed=241;
 int brightness_label,brightness,direction_label,direction,divider,color_label,picker,color,height;
};
constexpr RgbLayout rgb_layout(bool speed,bool direction,bool colors) noexcept {
 RgbLayout r{};
 r.brightness_label=speed?271:221;r.brightness=r.brightness_label+20;
 int end=r.brightness+28;
 r.direction_label=end+8;r.direction=r.direction_label+20;
 if(direction)end=r.direction+28;
 r.divider=end+10;r.color_label=r.divider+8;r.picker=r.color_label+22;r.color=r.picker+34;
 r.height=(colors?r.color+25:end)+margin;
 return r;
}
constexpr int system_height(bool expanded,int extra=0) noexcept {return panel_top+panel_height(expanded)+extra;}
// A large System page must fit the work area; the unused content is scrollable.
constexpr int viewport_height(int desired,int available) noexcept {return desired<available?desired:available;}
constexpr int scroll_limit(int content,int viewport) noexcept {return content>viewport?content-viewport:0;}
constexpr int clamp_scroll(int pos,int content,int viewport) noexcept {return pos<0?0:pos>scroll_limit(content,viewport)?scroll_limit(content,viewport):pos;}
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
