#pragma once
#include <GDIHistory.hpp>

namespace temperature_history {
inline constexpr std::size_t capacity = 3602;
inline constexpr auto ranges = gdi_engine::history_ranges;

struct History : gdi_engine::TemperatureHistory {
    bool close_on_blur = false, menu_open = false;
};
}
