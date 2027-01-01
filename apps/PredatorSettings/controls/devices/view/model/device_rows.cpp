#include "../../devices_panel.hpp"

namespace devices_panel {

namespace {

const wchar_t *state_name(devices_core::State state) {
    switch (state) {
    case devices_core::State::Connected: return L"Conectado";
    case devices_core::State::Paired: return L"Emparejado";
    case devices_core::State::Disconnected: return L"Desconectado";
    case devices_core::State::Available: return L"Disponible";
    case devices_core::State::Disabled: return L"Deshabilitado";
    case devices_core::State::Problem: return L"Problema";
    default: return L"";
    }
}

const wchar_t *transport_name(devices_core::Transport transport) {
    switch (transport) {
    case devices_core::Transport::Serial: return L"Serie";
    case devices_core::Transport::Usb: return L"USB";
    case devices_core::Transport::Bluetooth: return L"Bluetooth";
    case devices_core::Transport::Display: return L"Pantalla";
    case devices_core::Transport::Audio: return L"Audio";
    case devices_core::Transport::Ethernet: return L"Ethernet";
    case devices_core::Transport::Wifi: return L"Wi-Fi";
    case devices_core::Transport::Nvme: return L"NVMe";
    case devices_core::Transport::Sata: return L"SATA";
    case devices_core::Transport::Scsi: return L"SCSI";
    case devices_core::Transport::UsbStorage: return L"Almacenamiento USB";
    case devices_core::Transport::Thunderbolt: return L"Thunderbolt / USB4";
    case devices_core::Transport::Virtual: return L"Virtual";
    default: return L"";
    }
}

} // namespace

std::vector<std::pair<std::wstring, std::wstring>> expanded_metadata(const Item &item) {
    std::vector<std::pair<std::wstring, std::wstring>> result;
    const auto add = [&](const wchar_t *label, const std::wstring &value) {
        if (!value.empty())
            result.emplace_back(label, value);
    };
    add(L"Estado", state_name(item.state));
    add(L"Conexión", transport_name(item.transport));
    add(L"Fabricante", item.manufacturer);
    add(L"Hardware ID", item.hardware_id);
    add(L"Instancia", item.instance);
    add(L"Contenedor", item.container_id);
    add(L"Ubicación", item.location);
    add(L"Controlador", item.driver);
    add(L"Servicio", item.service);
    add(L"Puerto", item.port);
    if (item.problem_code)
        result.emplace_back(L"Código de problema", std::to_wstring(item.problem_code));
    return result;
}

std::vector<std::pair<std::wstring, std::wstring>> card_metadata(const Item &item) {
    auto result = expanded_metadata(item);
    result.erase(std::remove_if(result.begin(), result.end(),
                                [](const auto &m) { return m.first == L"Estado" || m.first == L"Conexión"; }),
                 result.end());
    for (auto &m : result)
        if (m.first == L"Hardware ID")
            m.first = L"ID de hardware";
    return result;
}

bool copyable(const std::wstring &label) {
    return label == L"ID de hardware" || label == L"Instancia" || label == L"Contenedor";
}

Panel::Panel(Audio::Session &a, HFONT f) : audio(a), font(f) {}

void Panel::refresh(unsigned mask) {
    if (worker.joinable()) { // Ya hay una búsqueda: se repite al terminar.
        dirty.fetch_or(mask, std::memory_order_relaxed);
        return;
    }
    worker = std::thread([this, mask, data = groups, target = window]() mutable {
        try {
            const auto clear = [&data](std::initializer_list<int> list) {
                for (int i : list)
                    data[i].items.clear();
            };
            if (mask & RefreshPnp) {
                clear({0, 1, 5, 6});
                pnp(data);
            }
            if (mask & RefreshDisplay) {
                clear({2});
                displays(data[2]);
            }
            if (mask & RefreshNetwork) {
                clear({3});
                network(data[3]);
            }
            if (mask & RefreshStorage) {
                clear({4});
                storage(data[4]);
            }
        } catch (...) {
        }
        scanned_groups = std::move(data);
        PostMessageW(target, scanned, 0, 0);
    });
}

void Panel::apply() {
    if (!worker.joinable())
        return;
    worker.join();
    groups = std::move(scanned_groups);
    const bool first = !loaded;
    loaded = true;
    std::vector<Item> snapshot;
    for (auto &group : groups)
        for (auto &record : group.items) {
            record.category = group.type;
            snapshot.push_back(record);
        }
    const auto diff = registry.replace(std::move(snapshot));
    if (!diff.changed() && !first)
        return; // A notification that did not change the inventory should not rebuild controls.

    for (auto &group : groups)
        group.items.clear();
    for (auto &group : groups)
        for (const auto &record : registry.records())
            if (record.category == group.type)
                group.items.push_back(record);

    rows.clear();
    copied_line = -1;
    const auto add_row = [this](int group, int item) { rows.push_back({group, item}); };
    for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
        auto &items = groups[i].items;
        if (items.empty())
            continue;
        std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.title < b.title; });
        add_row(i, -1);
        for (int j = 0; j < static_cast<int>(items.size()); ++j)
            add_row(i, j);
    }
    layout();
}

// Alto lógico; 0 = oculta por estar su grupo plegado.
int Panel::row_height(size_t index) const {
    if (index >= rows.size())
        return 0;
    const Row &row = rows[index];
    if (row.item < 0)
        return group_h;
    if (row.group != open_group)
        return 0;
    const Item &item = groups[row.group].items[row.item];
    if (devices_core::Registry::identity(item.category, item.key) != expanded_id)
        return item_h;
    const auto count = static_cast<int>(card_metadata(item).size());
    return count ? item_h + count * line_h + card_extra : item_h;
}

void Panel::layout() {
    tops.clear();
    int y = margin;
    for (size_t i = 0; i < rows.size(); ++i) {
        tops.push_back(y);
        y += row_height(i);
    }
    const int content = rows.empty() ? 44 : y + margin;
    fit_scroll(window, anchor, dpi, area, panel_width, content, margin, bar);
    const int shown = (std::min)(content, popup_limit) - margin;
    SetWindowPos(canvas, nullptr, area.left, area.top + gdi_engine::scale(margin, dpi), area.right - area.left,
                 gdi_engine::scale(shown, dpi), SWP_NOZORDER | SWP_NOACTIVATE);
    redraw_popup(window);
}
} // namespace devices_panel
