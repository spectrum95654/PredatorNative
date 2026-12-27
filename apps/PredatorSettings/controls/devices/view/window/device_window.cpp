#include "../../devices_panel.hpp"

namespace devices_panel {

bool Panel::init(HWND h, RECT r, unsigned dpi, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    try {
        s.window = h;
        s.receiver = h;
        CM_NOTIFY_FILTER filter{};
        filter.cbSize = sizeof(filter);
        filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE;
        filter.Flags = CM_NOTIFY_FILTER_FLAG_ALL_DEVICE_INSTANCES;
        CM_Register_Notification(&filter, &s, pnp_event, &s.notification);
        NotifyIpInterfaceChange(AF_UNSPEC, net_event, &s, FALSE, &s.network_notification);
        NotifyUnicastIpAddressChange(AF_INET, address_event, &s, FALSE, &s.address_notification);
        filter = {};
        filter.cbSize = sizeof(filter);
        filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
        filter.Flags = CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES;
        CM_Register_Notification(&filter, &s, pnp_event, &s.interfaces);
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        s.refresh();
        gdi_engine::GridColumn cols[] = {{L"Dispositivo", 270}, {L"Estado / detalle", 190}};
        s.grid = gdi_engine::create_grid(h, 1, cols, 2, static_cast<int>(s.rows.size()), text, &s);
        if (!s.grid)
            return false;
        gdi_engine::GridStyle style;
        style.row_height = 26;
        style.stretch_last = true;
        gdi_engine::grid_set_style(s.grid, style);
        gdi_engine::grid_set_tree(s.grid, tree, toggle);
        gdi_engine::grid_set_visual(s.grid, visual);
        gdi_engine::place(s.grid, r.left, r.top + px(24), r.right - r.left, r.bottom - r.top - px(78));
        SendMessageW(s.grid, WM_SETFONT, reinterpret_cast<WPARAM>(s.font), TRUE);
        return true;
    } catch (...) {
        return false;
    }
}

void Panel::destroy(HWND, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    s.receiver = nullptr;
    if (s.notification)
        CM_Unregister_Notification(s.notification);
    if (s.interfaces)
        CM_Unregister_Notification(s.interfaces);
    if (s.network_notification)
        CancelMibChangeNotify2(s.network_notification);
    if (s.address_notification)
        CancelMibChangeNotify2(s.address_notification);
    s.address_notification = nullptr;
    s.notification = nullptr;
    s.interfaces = nullptr;
    s.network_notification = nullptr;
}

void Panel::paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
    gdi_engine::DrawContext c(dc, dpi, t);
    c.text({r.left, r.top, r.right, r.top + px(22)}, L"Dispositivos conectados", s.font, t.text,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    try {
        const int y = r.bottom - px(48), mid = (r.left + r.right) / 2;
        dark_ui::rounded(dc, {r.left, y, r.right, r.bottom}, px(6), t.surface, t.border);
        gdi_engine::draw(dc, r.left + px(15), y + px(12), px(16),
                         s.net_name == L"Wi-Fi" ? gdi_engine::Glyph::Wifi : gdi_engine::Glyph::Ethernet,
                         t.text, t.surface);
        c.text({r.left + px(28), y, mid, y + px(24)}, s.net_name.c_str(), s.font, t.text,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        auto ip = L"IP: " + s.net_ip;
        c.text({mid, y, r.right - px(8), y + px(24)}, ip.c_str(), s.font, t.text,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        auto rx = L"↓ Recepción: " + s.net_rx, tx = L"↑ Transmisión: " + s.net_tx;
        c.text({r.left + px(8), y + px(24), mid, y + px(48)}, rx.c_str(), s.font, t.text,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        c.text({mid, y + px(24), r.right - px(8), y + px(48)}, tx.c_str(), s.font, t.text,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    } catch (...) {}
}

void show(HWND anchor, Audio::Session &audio, HFONT font) {
    Panel p(audio, font);
    gdi_engine::PopupPanelConfig cfg;
    cfg.title = L"Dispositivos conectados";
    cfg.width = 480;
    cfg.height = 350;
    cfg.prefer_above = true;
    cfg.context = &p;
    cfg.initialize = Panel::init;
    cfg.destroy = Panel::destroy;
    cfg.paint = Panel::paint;
    cfg.message = Panel::message;
    gdi_engine::show_popup_panel(anchor, cfg);
}
} // namespace devices_panel
