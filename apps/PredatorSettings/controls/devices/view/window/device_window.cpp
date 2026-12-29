#include "../../devices_panel.hpp"

namespace devices_panel {

bool Panel::init(HWND h, RECT r, unsigned dpi, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    try {
        s.window = h;
        s.receiver = h;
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
    auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
    r.right = s.area.right;
    gdi_engine::DrawContext c(dc, dpi, t);

    // Fixed header: all primary information is visible without hover tooltips.
    gdi_engine::draw(dc, r.left + px(22), r.top + px(25), px(30), gdi_engine::Glyph::Usb, t.accent, t.surface);
    c.text({r.left + px(48), r.top + px(7), r.right - px(12), r.top + px(36)},
           L"Dispositivos conectados", s.font, t.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const size_t total = s.registry.records().size();
    const std::wstring summary = std::to_wstring(total) +
                                 (total == 1 ? L" dispositivo detectado" : L" dispositivos detectados");
    c.text({r.left + px(48), r.top + px(34), r.right - px(12), r.top + px(56)}, summary.c_str(), s.font, t.muted,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    if (s.rows.empty()) {
        c.text({r.left + px(12), r.top + px(header_height + 18), r.right - px(12),
                r.top + px(header_height + 54)},
               L"No hay dispositivos para mostrar", s.font, t.muted,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    const int saved = SaveDC(dc);
    if (s.bar.visible())
        IntersectClipRect(dc, r.left, r.top + px(header_height), r.right, r.top + px(popup_limit));

    for (size_t i = 0; i < s.rows.size() && i < s.tops.size(); ++i) {
        if (s.rows[i].item >= 0)
            continue;
        const int y = r.top + px(s.tops[i] - s.bar.position());
        const auto &group = s.groups[s.rows[i].group];
        const int middle = y + px(14);
        gdi_engine::draw(dc, r.left + px(14), middle, px(15), group.icon, t.muted, t.surface);
        c.text({r.left + px(29), y, r.right - px(42), y + px(28)}, group.title, s.font, t.text,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        const std::wstring count = std::to_wstring(group.items.size());
        c.text({r.right - px(36), y, r.right - px(10), y + px(28)}, count.c_str(), s.font, t.muted,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    RestoreDC(dc, saved);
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
