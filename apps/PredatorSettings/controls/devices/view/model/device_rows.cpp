#include "../../devices_panel.hpp"

namespace devices_panel {

Panel::Panel(Audio::Session &a, HFONT f) : audio(a), font(f) {}

void Panel::rebuild() {
    rows.clear();
    for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
        auto &g = groups[i];
        if (g.items.empty())
            continue;
        rows.push_back({i, -1, -1});
        if (!expanded.count(g.title))
            continue;
        for (int j = 0; j < static_cast<int>(g.items.size()); ++j) {
            auto &a = g.items[j];
            rows.push_back({i, j, -1});
            if (expanded.count(a.key)) {
                if (!a.manufacturer.empty())
                    rows.push_back({i, j, 0});
                if (!a.driver.empty())
                    rows.push_back({i, j, 1});
                if (!a.instance.empty())
                    rows.push_back({i, j, 2});
            }
        }
    }
}

void Panel::refresh() {
    for (auto &g : groups)
        g.items.clear();
    pnp(groups);
    bluetooth(groups[2]);
    displays(groups[3]);
    for (auto &a : audio.Devices())
        groups[4].items.push_back({a.id, a.name, L"Salida de audio"});
    for (auto &a : audio.Inputs())
        groups[4].items.push_back({a.id, a.name, L"Entrada de audio"});
    network(groups[5], net_name, net_ip, net_rx, net_tx);
    storage(groups[6]);
    for (auto &g : groups)
        std::sort(g.items.begin(), g.items.end(),
                  [](const Item &a, const Item &b) { return a.title < b.title; });
    rebuild();
    if (grid) {
        gdi_engine::grid_set_rows(grid, static_cast<int>(rows.size()));
        InvalidateRect(window, nullptr, FALSE);
    }
}
} // namespace devices_panel
