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
inline constexpr int width=618, inset=16, content=width-2*inset, half=(content-8)/2, header_extra=-11, panel_top=131+header_extra, margin=14, rgb_actions_y=130+header_extra,rgb_actions_height=30, devices_y=169+header_extra;
inline constexpr int navigation_top=32,navigation_height=66;
inline constexpr int mux_y=4, usb_y=4, combo_offset=21, combo_closed_height=32;
inline constexpr int battery_limit_y=72,overdrive_y=72,timer_y=107,post_y=107,
 windows_lock_y=142,battery_header_y=179,battery_header_height=30;
inline constexpr int telemetry_top=battery_header_y+44, telemetry_step=22, telemetry_height=20,telemetry_count=14;
inline constexpr unsigned calibration_index=13;
inline constexpr int collapsed_panel_height=battery_header_y+battery_header_height+margin;
inline constexpr int calibration_note_y=telemetry_top+7*telemetry_step+4;
inline constexpr int calibration_buttons_y=calibration_note_y+24;
inline constexpr int expanded_panel_height=calibration_buttons_y+28+margin;
constexpr int panel_height(bool expanded) noexcept {return expanded?expanded_panel_height:collapsed_panel_height;}
inline constexpr int section_gap=10,prefs_header_height=30;
constexpr int prefs_top(bool expanded) noexcept {return panel_height(expanded)-margin+section_gap;}
constexpr int prefs_body_end(bool open) noexcept {return open?99:prefs_header_height;}
constexpr int system_panel_height(bool expanded,bool prefs=false) noexcept {return prefs_top(expanded)+prefs_body_end(prefs)+margin;}
constexpr int preferences_extra_height(bool prefs=false) noexcept {return system_panel_height(false,prefs)-panel_height(false);}
inline constexpr int credits_height=section_gap+30,credits_body_height=68,calibration_confirm_height=76;
inline constexpr int edge_margin=12;
constexpr int anchored_edge(int start,int end,int extent,int gap=edge_margin) noexcept {
 return extent+2*gap<=end-start?end-extent-gap:(extent<=end-start?end-extent:start);
}
constexpr int system_extra(bool prefs,bool credits,bool calibration_confirm) noexcept {return preferences_extra_height(prefs)+credits_height+(credits?credits_body_height:0)+(calibration_confirm?calibration_confirm_height:0);}
// All RGB coordinates below are absolute logical client coordinates. The same
// model drives placement and window height; the preview absorbs space from hidden rows.
struct RgbLayout {int effect_label,effect,speed_label,speed,brightness_label,brightness,direction_label,direction,divider,preview,preview_height,picker,color,height;};
inline constexpr int rgb_preview_height=116;
inline constexpr int rgb_height=devices_y+42+20+28+8+20+28+18+rgb_preview_height+6+30+25+margin;
inline constexpr int thermal_mode_height=40, thermal_base_height=446, thermal_options_height=108,thermal_status_height=27;
inline constexpr int cooling_height=thermal_mode_height+thermal_base_height+thermal_status_height;
constexpr int thermal_graph_top(bool expanded) noexcept{return 36+(expanded?thermal_options_height:0);}
constexpr int thermal_graph_height(bool expanded) noexcept{return thermal_base_height-thermal_graph_top(expanded)-24;}
constexpr RgbLayout rgb_layout(bool speed,bool direction,bool colors) noexcept {
 RgbLayout r{};r.effect_label=r.brightness_label=devices_y+42;r.effect=r.brightness=r.effect_label+20;int end=r.brightness+28;
 r.speed_label=r.direction_label=end+8;r.speed=r.direction=r.speed_label+20;if(speed||direction)end=r.speed+28;
 r.divider=end+10;r.preview=r.divider+8;
 // Reserve the largest layout (speed plus color), and give unused rows to the preview.
 r.height=rgb_height;
 r.picker=r.height-margin-25-30;r.color=r.picker+30;
 r.preview_height=(colors?r.picker-6:r.height-margin)-r.preview;return r;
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
inline UsbCharge usb_mode(int i){if(!valid(Field::Usb,i))throw std::invalid_argument("USB selection");return {i!=0,static_cast<unsigned>(i*10)};}
inline int usb_index(UsbCharge s){if(s.enabled&&s.cutoff!=10&&s.cutoff!=20&&s.cutoff!=30)throw std::runtime_error("Unknown USB cutoff");return s.enabled?static_cast<int>(s.cutoff/10):0;}
constexpr bool can_apply(Field f,std::optional<int> observed,int requested,bool busy,bool writable) noexcept {
 return !busy&&writable&&observed.has_value()&&valid(f,*observed)&&valid(f,requested)&&*observed!=requested;
}
}
