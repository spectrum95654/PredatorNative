#include "../../cooling_panel.hpp"

namespace cooling_panel {

void Panel::update_history_hint() {
    if (!shown || thermal_view)
        return;
    auto text = L"Historial de temperaturas · " + history_graph::range_label(history.range);
    ui_status::context(panel, text.c_str());
}

void Panel::redraw_history() {
    if (panel && !thermal_view) {
        RECT r{};
        GetClientRect(panel, &r);
        r.left = px(16);
        r.top = px(graph_top());
        r.right = (std::max)(r.left + 1, r.right - px(16));
        r.bottom = (std::max)(r.top + 1, r.bottom - px(gap));
        InvalidateRect(panel, &r, FALSE);
    }
}

void Panel::record(predator::SensorChannel channel, std::optional<uint16_t> v, uint64_t tick) {
    int i = channel == predator::SensorChannel::CpuTemperature      ? 0
            : channel == predator::SensorChannel::GpuTemperature    ? 1
            : channel == predator::SensorChannel::SystemTemperature ? 2
                                                                    : -1;
    if (i >= 0) {
        history.add(static_cast<unsigned>(i), tick, v.value_or(0));
        redraw_history();
    } else if (channel == predator::SensorChannel::CpuRpm || channel == predator::SensorChannel::GpuRpm)
        set_rpm(channel == predator::SensorChannel::GpuRpm ? 1 : 0, v);
}
} // namespace cooling_panel
