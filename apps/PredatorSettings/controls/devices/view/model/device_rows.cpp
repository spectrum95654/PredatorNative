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
    if (mask & RefreshPnp) {
        groups[0].items.clear();
        groups[1].items.clear();
        groups[7].items.clear();
        groups[8].items.clear();
        groups[9].items.clear();
        groups[10].items.clear();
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
    const auto add_row = [this](int group, int item, const wchar_t *name) {
        rows.push_back({group, item});
        lines.push_back(CreateWindowExW(
            0, L"BUTTON", name, WS_CHILD | WS_CLIPSIBLINGS | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 0, 0, window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(1000 + rows.size() - 1)), GetModuleHandleW(nullptr),
            nullptr));
    };
    for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
        auto &items = groups[i].items;
        if (items.empty())
            continue;
        std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.title < b.title; });
        add_row(i, -1, groups[i].title);
        for (int j = 0; j < static_cast<int>(items.size()); ++j)
            add_row(i, j, items[j].title.c_str());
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
    fit_scroll(window, anchor, dpi, area, panel_width, rows.empty() ? 44 : y + margin, margin, bar);
    for (size_t i = 0; i < rows.size() && i < lines.size(); ++i) {
        const int height = row_height(i);
        if (lines[i])
            place_row(lines[i], bar, area, dpi, area.left, tops[i], area.right - area.left, height, margin,
                      height > 0);
    }
    redraw_popup(window);
}
} // namespace devices_panel
