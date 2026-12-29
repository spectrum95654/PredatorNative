#include "../../devices_panel.hpp"

namespace devices_panel {

Panel::Panel(Audio::Session &a, HFONT f) : audio(a), font(f) {}

void Panel::refresh() {
    for (auto &g : groups)
        g.items.clear();
    pnp(groups);
    bluetooth(groups[2]);
    displays(groups[3]);
    for (auto &a : audio.Devices())
        groups[4].items.push_back({a.id, a.name, L"Salida"});
    for (auto &a : audio.Inputs())
        groups[4].items.push_back({a.id, a.name, L"Entrada"});
    network(groups[5]);
    storage(groups[6]);
    for (HWND h : lines)
        DestroyWindow(h);
    lines.clear();
    rows.clear();
    for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
        auto &items = groups[i].items;
        if (items.empty())
            continue;
        std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.title < b.title; });
        rows.push_back({i, -1});
        for (int j = 0; j < static_cast<int>(items.size()); ++j) {
            rows.push_back({i, j});
            // Cada fila es un STATIC dibujado aquí; SS_NOTIFY permite el aviso al pasar el ratón.
            const HWND line = CreateWindowExW(
                0, L"STATIC", items[j].title.c_str(), WS_CHILD | SS_OWNERDRAW | SS_NOTIFY, 0, 0, 0, 0, window,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(1000 + rows.size() - 1)), GetModuleHandleW(nullptr),
                nullptr);
            std::wstring tip;
            for (const auto &part : {items[j].manufacturer, items[j].driver, items[j].instance})
                if (!part.empty())
                    tip += (tip.empty() ? L"" : L" · ") + part;
            if (!tip.empty())
                gdi_engine::set_gdi_engine_tooltip(line, tip.c_str());
            lines.push_back(line);
        }
    }
    layout();
}

void Panel::layout() {
    auto px = [this](int n) { return gdi_engine::scale(n, dpi); };
    tops.clear();
    int y = 30;
    for (const auto &row : rows) {
        tops.push_back(y);
        y += row.item < 0 ? 24 : 28;
    }
    fit_scroll(window, anchor, dpi, area, 400, y + 4, 28, bar);
    size_t next = 0;
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].item >= 0 && next < lines.size()) {
            int top = tops[i];
            const bool in = scroll_row(bar, top, 28, 28);
            gdi_engine::place(lines[next], area.left, area.top + px(top), area.right - area.left, px(28));
            ShowWindow(lines[next++], in ? SW_SHOW : SW_HIDE);
        }
    InvalidateRect(window, nullptr, FALSE);
}
} // namespace devices_panel
