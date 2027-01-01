#include "../../devices_panel.hpp"

namespace devices_panel {

bool Panel::init(HWND h, RECT r, unsigned dpi, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    try {
        s.window = h;
        s.receiver = h;
        // Todo el panel y sus filas se componen fuera de pantalla: sin parpadeos al desplazar.
        SetWindowLongPtrW(h, GWL_EXSTYLE, GetWindowLongPtrW(h, GWL_EXSTYLE) | WS_EX_COMPOSITED);
        s.dirty.store(RefreshNone, std::memory_order_release);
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
        s.dpi = dpi;
        s.area = r;
        s.refresh();
        return true;
    } catch (...) {
        return false;
    }
}

void Panel::destroy(HWND, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    s.receiver = nullptr;
    KillTimer(s.window, refresh_timer);
    s.bar.destroy();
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
    if (!s.rows.empty())
        return; // Las filas, incluidos los grupos, se dibujan solas.
    auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
    r.right = s.area.right;
    gdi_engine::DrawContext c(dc, dpi, t);
    c.text({r.left + px(12), r.top + px(8), r.right - px(12), r.top + px(36)}, L"No hay dispositivos para mostrar",
           s.font, t.muted, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void show(HWND anchor, Audio::Session &audio, HFONT font) {
    Panel p(audio, font);
    p.anchor = anchor;
    gdi_engine::PopupPanelConfig cfg;
    cfg.title = L"Dispositivos conectados";
    cfg.width = Panel::panel_width;
    cfg.height = 150;
    cfg.prefer_above = true;
    cfg.context = &p;
    cfg.initialize = Panel::init;
    cfg.destroy = Panel::destroy;
    cfg.paint = Panel::paint;
    cfg.message = Panel::message;
    gdi_engine::show_popup_panel(anchor, cfg);
}
} // namespace devices_panel
