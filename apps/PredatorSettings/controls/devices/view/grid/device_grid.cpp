#include "../../devices_panel.hpp"

namespace devices_panel {

gdi_engine::GridCellVisual Panel::visual(void *p, int row, int col) noexcept {
    gdi_engine::GridCellVisual v{};
    auto &s = *static_cast<Panel *>(p);
    if (col || row < 0 || row >= static_cast<int>(s.rows.size()))
        return v;
    auto r = s.rows[row];
    if (r.detail >= 0)
        return v;
    switch (r.group) {
    case 0:
        v.painter = glyph<gdi_engine::Glyph::Terminal>;
        break;
    case 1:
        v.painter = glyph<gdi_engine::Glyph::Usb>;
        break;
    case 2:
        v.painter = glyph<gdi_engine::Glyph::Bluetooth>;
        break;
    case 3:
        v.painter = glyph<gdi_engine::Glyph::Monitor>;
        break;
    case 4:
        v.painter = glyph<gdi_engine::Glyph::Activity>;
        break;
    case 5:
        v.painter = glyph<gdi_engine::Glyph::Ethernet>;
        break;
    case 6:
        v.painter = glyph<gdi_engine::Glyph::Drive>;
        break;
    case 7:
        v.painter = glyph<gdi_engine::Glyph::Usb>;
        break;
    }
    if (r.item >= 0) {
        const auto &item = s.groups[r.group].items[r.item];
        if (r.group == 1) {
            if (item.title.find(L"Mouse") != std::wstring::npos ||
                item.title.find(L"mouse") != std::wstring::npos)
                v.painter = glyph<gdi_engine::Glyph::Mouse>;
            else if (item.title.find(L"Keyboard") != std::wstring::npos)
                v.painter = pred_glyph<gdi_engine::PredatorGlyph::RgbDeviceKeyboard>;
        } else if (r.group == 4 && item.detail == L"Entrada de audio")
            v.painter = pred_glyph<gdi_engine::PredatorGlyph::OsdMicActive>;
        else if (r.group == 5 && (item.title.find(L"Wi-Fi") != std::wstring::npos ||
                                  item.title.find(L"Wireless") != std::wstring::npos))
            v.painter = glyph<gdi_engine::Glyph::Wifi>;
    }
    return v;
}

void Panel::text(void *p, int row, int col, wchar_t *buf, int capacity) noexcept {
    auto &s = *static_cast<Panel *>(p);
    if (row < 0 || row >= static_cast<int>(s.rows.size()) || capacity <= 0)
        return;
    try {
        auto r = s.rows[row];
        auto &g = s.groups[r.group];
        std::wstring v;
        if (r.item < 0)
            v = col ? std::to_wstring(g.items.size()) : g.title;
        else {
            auto &a = g.items[r.item];
            if (r.detail < 0)
                v = col ? a.detail : a.title;
            else if (r.detail == 0)
                v = col ? a.manufacturer : L"Fabricante";
            else if (r.detail == 1)
                v = col ? a.driver : L"Controlador";
            else
                v = col ? a.instance : L"ID de instancia";
        }
        wcsncpy_s(buf, capacity, v.c_str(), _TRUNCATE);
    } catch (...) {
        buf[0] = 0;
    }
}

gdi_engine::GridTreeNode Panel::tree(void *p, int row) noexcept {
    auto &s = *static_cast<Panel *>(p);
    if (row < 0 || row >= static_cast<int>(s.rows.size()))
        return {};
    auto r = s.rows[row];
    auto &g = s.groups[r.group];
    if (r.item < 0)
        return {0, true, s.expanded.count(g.title) != 0};
    auto &a = g.items[r.item];
    return r.detail >= 0 ? gdi_engine::GridTreeNode{2, false, false}
                         : gdi_engine::GridTreeNode{
                               1, !a.manufacturer.empty() || !a.driver.empty() || !a.instance.empty(),
                               s.expanded.count(a.key) != 0};
}

int Panel::toggle(void *p, int row) noexcept {
    auto &s = *static_cast<Panel *>(p);
    try {
        if (row < 0 || row >= static_cast<int>(s.rows.size()))
            return -1;
        auto r = s.rows[row];
        auto &g = s.groups[r.group];
        if (r.detail >= 0)
            return -1;
        std::wstring key = r.item < 0 ? g.title : g.items[r.item].key;
        if (!s.expanded.erase(key))
            s.expanded.insert(key);
        s.rebuild();
        return static_cast<int>(s.rows.size());
    } catch (...) {
        return -1;
    }
}
} // namespace devices_panel
