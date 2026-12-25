#pragma once
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/page_layout.hpp>
#endif
#include "predator/config_protocol.hpp"
#include "predator/battery.hpp"
#include <optional>
#include <array>
#include <stdexcept>

namespace predator::settings {
enum class Field : unsigned { Mux, Battery, Usb, Overdrive, PostAnimation, WindowsLock };
constexpr unsigned count = 6;

namespace control_ids {
inline constexpr int select_base = 100, battery_expand = 150, cal_start = 160, cal_cancel = 161,
                     cal_yes = 162, cal_no = 163, prefs_expand = 169, prefs_reset = 170, hardware_info = 171,
                     prefs_export = 172, prefs_import = 173, timer_switch = 400;

constexpr bool unique() noexcept {
    const std::array<int, 16> ids{{select_base, select_base + 1, select_base + 2, select_base + 3,
                                   select_base + 4, select_base + 5, battery_expand, cal_start, cal_cancel,
                                   cal_yes, cal_no, prefs_expand, prefs_reset, hardware_info, prefs_export,
                                   prefs_import}};
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (ids[i] == timer_switch)
            return false;
        for (std::size_t j = i + 1; j < ids.size(); ++j)
            if (ids[i] == ids[j])
                return false;
    }
    return true;
}

static_assert(unique(), "System controls must have unique IDs within the same HWND parent");
}

inline constexpr unsigned cooling_interval_ms() noexcept {
    return 1000u;
}

// UI-thread-only coalescing: one refresh after any burst, only when visible and idle.
struct BatteryRefresh {
    bool pending = false;

    void request(bool visible) noexcept {
        if (visible)
            pending = true;
    }

    void cancel() noexcept {
        pending = false;
    }

    bool take(bool visible, bool available, bool busy, bool closing) noexcept {
        if (!visible || closing) {
            cancel();
            return false;
        }
        if (!pending || !available || busy)
            return false;
        pending = false;
        return true;
    }
};

// Logical client geometry at 96 DPI. Combo dropdown lists are not part of the closed page height.
#ifdef PREDATOR_NEXUS_SHARED
namespace layout=nexus::ui::layout;
#else
namespace layout {
inline constexpr int vertical_gap = 6;
inline constexpr int navigation_top = 32, navigation_height = 66;
inline constexpr int width = 618, inset = 16, content = width - 2 * inset, half = (content - 8) / 2,
                     header_extra = -23, panel_top = navigation_top + navigation_height + vertical_gap,
                     margin = 14, rgb_actions_y = panel_top, rgb_actions_height = 30,
                     devices_y = rgb_actions_y + rgb_actions_height + vertical_gap;

constexpr int next_row(int y, int height) noexcept {
    return y + height + vertical_gap;
}

inline constexpr int mux_y = 0, usb_y = 0, combo_offset = 0, combo_closed_height = 30;
inline constexpr int battery_limit_y = mux_y + combo_closed_height + vertical_gap,
                     overdrive_y = battery_limit_y, timer_y = next_row(battery_limit_y, 24), post_y = timer_y,
                     windows_lock_y = next_row(timer_y, 24),
                     battery_header_y = windows_lock_y + 24 + vertical_gap, battery_header_height = 30;
inline constexpr int telemetry_top = battery_header_y + battery_header_height + vertical_gap,
                     telemetry_step = 20 + vertical_gap, telemetry_height = 20, telemetry_count = 14;
inline constexpr unsigned calibration_index = 13;
inline constexpr int collapsed_panel_height = battery_header_y + battery_header_height + margin;
inline constexpr int calibration_note_y = telemetry_top + 7 * telemetry_step;
inline constexpr int calibration_buttons_y = next_row(calibration_note_y, 20);
inline constexpr int expanded_panel_height = calibration_buttons_y + 28 + margin;

constexpr int panel_height(bool expanded) noexcept {
    return expanded ? expanded_panel_height : collapsed_panel_height;
}

inline constexpr int section_gap = vertical_gap, prefs_header_height = 30;

constexpr int prefs_top(bool /*expanded*/) noexcept {
    return battery_header_y;
}

constexpr int prefs_body_end(bool open) noexcept {
    return open ? 3 * prefs_header_height + 2 * vertical_gap : prefs_header_height;
}

constexpr int system_panel_height(bool expanded, bool prefs = false) noexcept {
    return expanded ? expanded_panel_height : (battery_header_y + prefs_body_end(prefs) + margin);
}

constexpr int preferences_extra_height(bool prefs = false) noexcept {
    return system_panel_height(false, prefs) - panel_height(false);
}

inline constexpr int calibration_confirm_height = 76;
inline constexpr int edge_margin = 12;

constexpr int anchored_edge(int start, int end, int extent, int gap = edge_margin) noexcept {
    return extent + 2 * gap <= end - start ? end - extent - gap
                                           : (extent <= end - start ? end - extent : start);
}

constexpr int system_extra(bool prefs, bool calibration_confirm) noexcept {
    return preferences_extra_height(prefs) + (calibration_confirm ? calibration_confirm_height : 0);
}

// All RGB coordinates below are absolute logical client coordinates. The same
// model drives placement and window height; the preview absorbs space from hidden rows.
struct RgbLayout {
    int effect_label, effect, speed_label, speed, brightness_label, brightness, direction_label, direction,
        divider, preview, preview_height, picker, color, height;
};

inline constexpr int rgb_preview_height = 116;
inline constexpr int rgb_height = devices_y + 34 + vertical_gap + 18 + vertical_gap + 30 + vertical_gap + 18 +
                                  vertical_gap + 30 + vertical_gap + 2 + vertical_gap + rgb_preview_height +
                                  vertical_gap + 26 + vertical_gap + 25 + margin;
inline constexpr int thermal_mode_height = 30 + vertical_gap, thermal_base_height = 473,
                     thermal_options_height = 72, thermal_status_height = 0;
inline constexpr int cooling_height = thermal_mode_height + thermal_base_height + thermal_status_height;

constexpr int thermal_graph_top(bool expanded) noexcept {
    return 28 + vertical_gap + (expanded ? thermal_options_height : 0);
}

constexpr int graph_extent(int available, int top, int bottom_gap = vertical_gap) noexcept {
    return available > top + bottom_gap ? available - top - bottom_gap : 1;
}

constexpr int thermal_graph_height(bool expanded) noexcept {
    return graph_extent(thermal_base_height, thermal_graph_top(expanded));
}

constexpr RgbLayout rgb_layout(bool speed, bool direction, bool colors) noexcept {
    RgbLayout r{};
    r.effect_label = r.brightness_label = next_row(devices_y, 34);
    r.effect = r.brightness = next_row(r.effect_label, 18);
    int end = r.brightness + 30;
    r.speed_label = r.direction_label = end + vertical_gap;
    r.speed = r.direction = next_row(r.speed_label, 18);
    if (speed || direction)
        end = r.speed + 30;
    r.divider = end + vertical_gap;
    r.preview = next_row(r.divider, 2);
    // Reserve the largest layout (speed plus color), and give unused rows to the preview.
    r.height = rgb_height;
    r.picker = r.height - margin - 25 - 26 - vertical_gap;
    r.color = next_row(r.picker, 26);
    r.preview_height = (colors ? r.picker - vertical_gap : r.height - margin) - r.preview;
    return r;
}

constexpr int system_height(bool expanded, int extra = 0) noexcept {
    return panel_top + panel_height(expanded) + extra;
}

// A large System page must fit the work area; the unused content is scrollable.
constexpr int viewport_height(int desired, int available) noexcept {
    return desired < available ? desired : available;
}

constexpr int scroll_limit(int content_height, int viewport) noexcept {
    return content_height > viewport ? content_height - viewport : 0;
}

constexpr int clamp_scroll(int pos, int content_height, int viewport) noexcept {
    return pos < 0                                        ? 0
           : pos > scroll_limit(content_height, viewport) ? scroll_limit(content_height, viewport)
                                                          : pos;
}
}
#endif

constexpr bool valid(Field f, int i) noexcept {
    switch (f) {
    case Field::Mux:
        return i >= 0 && i < 3;
    case Field::Battery:
    case Field::Overdrive:
    case Field::PostAnimation:
    case Field::WindowsLock:
        return i >= 0 && i < 2;
    case Field::Usb:
        return i >= 0 && i < 4;
    }
    return false;
}

inline MuxMode mux_mode(int i) {
    if (!valid(Field::Mux, i))
        throw std::invalid_argument("MUX selection");
    return static_cast<MuxMode>(i + 1);
}

inline int mux_index(MuxMode m) {
    const int i = static_cast<int>(m) - 1;
    if (!valid(Field::Mux, i))
        throw std::runtime_error("Unknown MUX state");
    return i;
}

inline UsbCharge usb_mode(int i) {
    if (!valid(Field::Usb, i))
        throw std::invalid_argument("USB selection");
    return {i != 0, static_cast<unsigned>(i * 10)};
}

inline int usb_index(UsbCharge s) {
    if (s.enabled && s.cutoff != 10 && s.cutoff != 20 && s.cutoff != 30)
        throw std::runtime_error("Unknown USB cutoff");
    return s.enabled ? static_cast<int>(s.cutoff / 10) : 0;
}

constexpr bool can_apply(Field f, std::optional<int> observed, int requested, bool busy,
                         bool writable) noexcept {
    return !busy && writable && observed.has_value() && valid(f, *observed) && valid(f, requested) &&
           *observed != requested;
}
}
