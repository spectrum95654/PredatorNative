#include "../../devices_panel.hpp"

namespace devices_panel {

Panel::Panel(Audio::Session &a, HFONT f) : audio(a), font(f) {}

void Panel::refresh(unsigned mask) {
    if (mask & RefreshPnp) {
        groups[0].items.clear();
        groups[1].items.clear();
        groups[7].items.clear();
        pnp(groups);
    }
    if (mask & RefreshBluetooth) {
        groups[2].items.clear();
        bluetooth(groups[2]);
    }
    if (mask & RefreshDisplay) {
        groups[3].items.clear();
        displays(groups[3]);
    }
    if (mask & RefreshAudio) {
        audio.RefreshDevices();
        groups[4].items.clear();
        const int selected_output = audio.Selected();
        const auto &outputs = audio.Devices();
        for (size_t i = 0; i < outputs.size(); ++i) {
            Item item{outputs[i].id, outputs[i].name,
                      static_cast<int>(i) == selected_output ? L"Salida · Predeterminada" : L"Salida"};
            item.category = devices_core::Category::Audio;
            item.transport = devices_core::Transport::Audio;
            item.state = devices_core::State::Available;
            groups[4].items.push_back(std::move(item));
        }
        const int selected_input = audio.SelectedInput();
        const auto &inputs = audio.Inputs();
        for (size_t i = 0; i < inputs.size(); ++i) {
            Item item{inputs[i].id, inputs[i].name,
                      static_cast<int>(i) == selected_input ? L"Entrada · Predeterminada" : L"Entrada"};
            item.category = devices_core::Category::Audio;
            item.transport = devices_core::Transport::Audio;
            item.state = devices_core::State::Available;
            groups[4].items.push_back(std::move(item));
        }
    }
    if (mask & RefreshNetwork) {
        groups[5].items.clear();
        network(groups[5]);
    }
    if (mask & RefreshStorage) {
        groups[6].items.clear();
        storage(groups[6]);
    }

    std::vector<Item> snapshot;
    for (auto &group : groups)
        for (auto &record : group.items) {
            record.category = group.type;
            snapshot.push_back(record);
        }
    const auto diff = registry.replace(std::move(snapshot));
    if (!diff.changed() && !lines.empty())
        return; // A notification that did not change the inventory should not rebuild controls.

    for (auto &group : groups)
        group.items.clear();
    for (auto &group : groups)
        for (const auto &record : registry.records())
            if (record.category == group.type)
                group.items.push_back(record);

    for (HWND h : lines)
        if (IsWindow(h))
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
            const HWND line = CreateWindowExW(
                0, L"STATIC", items[j].title.c_str(), WS_CHILD | SS_OWNERDRAW | SS_NOTIFY, 0, 0, 0, 0, window,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(1000 + rows.size() - 1)), GetModuleHandleW(nullptr),
                nullptr);
            std::wstring tip;
            const std::wstring details[] = {items[j].manufacturer, items[j].driver, items[j].hardware_id,
                                            items[j].container_id, items[j].location, items[j].service,
                                            items[j].port, items[j].instance};
            for (const auto &part : details)
                if (!part.empty())
                    tip += (tip.empty() ? L"" : L" · ") + part;
            if (items[j].problem_code)
                tip += (tip.empty() ? L"" : L" · ") + std::wstring(L"Problema ") +
                       std::to_wstring(items[j].problem_code);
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
