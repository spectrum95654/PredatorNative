#pragma once
#include "predator/config_protocol.hpp"
#include "predator/battery.hpp"
#include <optional>
#include <stdexcept>
namespace predator::settings {
enum class Field : unsigned { Mux, Battery, Usb, Overdrive, PostAnimation, WindowsLock };
constexpr unsigned count=6;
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
// Logical client geometry at 96 DPI. Combo dropdown lists are not part of the closed page height.
namespace layout {
inline constexpr int width=520, header_extra=16, panel_top=131+header_extra, margin=14, rgb_actions_y=130+header_extra,rgb_actions_height=30,rgb_actions_extra=40, devices_y=169+header_extra;
inline constexpr int navigation_top=73,navigation_height=66;
inline constexpr int mux_y=4, usb_y=64, combo_offset=21, combo_closed_height=32;
inline constexpr int battery_limit_y=132,overdrive_y=167,timer_y=202,post_y=237,
 windows_lock_y=post_y+35,battery_header_y=windows_lock_y+37,battery_header_height=30;
inline constexpr int telemetry_top=battery_header_y+44, telemetry_step=22, telemetry_height=20,telemetry_count=14;
inline constexpr unsigned calibration_index=13;
inline constexpr int collapsed_panel_height=battery_header_y+battery_header_height+margin;
inline constexpr int calibration_note_y=telemetry_top+telemetry_count*telemetry_step+4;
inline constexpr int calibration_buttons_y=calibration_note_y+24;
inline constexpr int expanded_panel_height=calibration_buttons_y+28+margin;
constexpr int panel_height(bool expanded) noexcept {return expanded?expanded_panel_height:collapsed_panel_height;}
inline constexpr int section_gap=10, cpu_header_height=30, cpu_selector_y=58, cpu_note_y=98,
 cpu_field_y=144, cpu_field_step=38,cpu_apply_y=296,cpu_apply_height=28;
constexpr int cpu_header_top(bool expanded) noexcept {return panel_height(expanded)-margin+section_gap;}
constexpr int cpu_body_end(bool open) noexcept {return open?cpu_apply_y+cpu_apply_height:cpu_header_height;}
inline constexpr int prefs_header_height=30, reset_note_offset=34, reset_note_height=38, reset_buttons_offset=78, prefs_button_height=30;
constexpr int prefs_top(bool expanded,bool open) noexcept {return cpu_header_top(expanded)+cpu_body_end(open)+section_gap;}
constexpr int prefs_body_end(bool open) noexcept {return open?reset_buttons_offset+prefs_button_height:prefs_header_height;}
constexpr int system_panel_height(bool expanded,bool open,bool prefs=false) noexcept {return prefs_top(expanded,open)+prefs_body_end(prefs)+margin;}
constexpr int cpu_extra_height(bool open,bool prefs=false) noexcept {return system_panel_height(false,open,prefs)-panel_height(false);}
inline constexpr int credits_height=section_gap+30,credits_body_height=68,calibration_confirm_height=76;
inline constexpr int edge_margin=12;
constexpr int anchored_edge(int start,int end,int extent,int gap=edge_margin) noexcept {
 return extent+2*gap<=end-start?end-extent-gap:(extent<=end-start?end-extent:start);
}
constexpr int system_extra(bool cpu,bool reset,bool credits,bool calibration_confirm) noexcept {return cpu_extra_height(cpu,reset)+credits_height+(credits?credits_body_height:0)+(calibration_confirm?calibration_confirm_height:0);}
// All RGB coordinates below are absolute logical client coordinates. The same
// model drives placement and window height; hidden rows never reserve space.
struct RgbLayout {
 int effect_label=169+rgb_actions_extra+header_extra,effect=189+rgb_actions_extra+header_extra,speed_label=221+rgb_actions_extra+header_extra,speed=241+rgb_actions_extra+header_extra;
 int brightness_label,brightness,direction_label,direction,divider,color_label,picker,color,height;
};
constexpr RgbLayout rgb_layout(bool speed,bool direction,bool colors) noexcept {
 RgbLayout r{};
 r.speed_label=229+rgb_actions_extra+header_extra;r.speed=249+rgb_actions_extra+header_extra;
 r.brightness_label=(speed?285:229)+rgb_actions_extra+header_extra;r.brightness=r.brightness_label+20;
 int end=r.brightness+28;
 r.direction_label=end+8;r.direction=r.direction_label+20;
 if(direction)end=r.direction+28;
 r.divider=end+12;r.color_label=r.divider+10;r.picker=r.color_label+24;r.color=r.picker+40;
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
 switch(f){case Field::Mux:return i>=0&&i<3;case Field::Battery:case Field::Overdrive:case Field::PostAnimation:case Field::WindowsLock:return i>=0&&i<2;case Field::Usb:return i>=0&&i<4;}return false;
}
inline MuxMode mux_mode(int i){if(!valid(Field::Mux,i))throw std::invalid_argument("MUX selection");return static_cast<MuxMode>(i+1);}
inline int mux_index(MuxMode m){const int i=static_cast<int>(m)-1;if(!valid(Field::Mux,i))throw std::runtime_error("Unknown MUX state");return i;}
inline UsbCharge usb_mode(int i){if(!valid(Field::Usb,i))throw std::invalid_argument("USB selection");return {i!=0,i?static_cast<unsigned>(i*10):30u};}
inline int usb_index(UsbCharge s){if(s.cutoff!=10&&s.cutoff!=20&&s.cutoff!=30)throw std::runtime_error("Unknown USB cutoff");return s.enabled?static_cast<int>(s.cutoff/10):0;}
constexpr bool can_apply(Field f,std::optional<int> observed,int requested,bool busy,bool writable) noexcept {
 return !busy&&writable&&observed.has_value()&&valid(f,*observed)&&valid(f,requested)&&*observed!=requested;
}
}
