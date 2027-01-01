#include <winsock2.h>
#include "wifi_popup.hpp"
#include "wifi_data.hpp"
#include "ui/dark_ui.hpp"
#include "controls/connectivity/radio/radio.hpp"
#include "../popup_fit.hpp"
#include <GDIControls.hpp>
#include <GDINativeHost.hpp>
#include <GDIPopup.hpp>
#include <GDITheme.hpp>
#include <GDIVisualMetrics.hpp>
#include <shellapi.h>
#include <algorithm>

// Lista agrupada: conectada, guardadas y otras redes. Se actualiza con los avisos de Windows.
namespace wifi_popup {
namespace {
constexpr UINT changed = WM_APP + 197, wlan_changed = WM_APP + 198;
constexpr int power_id = 3, scan_id = 4, more_id = 5, action_id = 10, line_id = 100;
constexpr int rows = 30, others_shown = 8;
constexpr int row_height = 30, label_height = 20, button_width = 122;
constexpr UINT_PTR tick = 1;
constexpr ULONGLONG scan_timeout_ms = 10000;

struct Label {
    int top;
    const wchar_t *text;
};

struct Panel {
    HFONT font{};
    HWND anchor{}, window{}, power{}, scan{}, more{}, action[rows]{}, line[rows]{};
    RECT area{};
    unsigned dpi = 96;
    HANDLE wlan{};
    GUID adapter{};
    bool ready = false, off = false, scanning = false, expanded = false;
    ULONGLONG scan_started = 0;
    ::Radios::Session radios;
    gdi_engine::ScrollBar bar;
    std::vector<Network> networks, visible;
    std::vector<Label> labels;
    std::wstring status, notice, link, tips[rows];
    int labelled[rows]{}, link_top = -1, status_top = -1, notice_top = -1, more_count = 0;
    int wide = 360, content = 0, more_top = -1, tops[rows]{}; // Disposición calculada por refresh.
};

// Llega desde un hilo de Windows: solo avisa a la ventana.
void WINAPI wlan_event(PWLAN_NOTIFICATION_DATA data, PVOID window) {
    if (!data || data->NotificationSource != WLAN_NOTIFICATION_SOURCE_ACM)
        return;
    switch (data->NotificationCode) {
    case wlan_notification_acm_scan_complete:
    case wlan_notification_acm_scan_fail:
    case wlan_notification_acm_connection_complete:
    case wlan_notification_acm_connection_attempt_fail:
    case wlan_notification_acm_disconnected:
        PostMessageW(static_cast<HWND>(window), wlan_changed, data->NotificationCode, 0);
    }
}

void start_scan(Panel &p) {
    if (!p.ready)
        return;
    p.scanning = WlanScan(p.wlan, &p.adapter, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
    p.scan_started = GetTickCount64();
    p.notice = p.scanning ? L"" : L"No se pudo buscar redes";
}

std::wstring meta_of(const Network &n) {
    std::wstring out;
    if (n.connected || !n.profile.empty()) {
        if (!n.band.empty())
            out = L"· " + n.band + L" ";
    } else if (!n.secured)
        out = L"· abierta ";
    return out + L"· " + std::to_wstring(n.quality) + L" %";
}

// La conectada y las guardadas primero; de las demás, unas pocas hasta pulsar "Ver más".
void choose_visible(Panel &p) {
    p.visible.clear();
    int others = 0, total = 0;
    for (const auto &n : p.networks) {
        const bool other = !n.connected && n.profile.empty();
        if (other)
            ++total;
        if (static_cast<int>(p.visible.size()) >= rows || (other && !p.expanded && others >= others_shown))
            continue;
        others += other;
        p.visible.push_back(n);
    }
    p.more_count = total - others;
}

int text_width(HDC dc, const Panel &p, const std::wstring &value) {
    SIZE size{};
    GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(value.size()), &size);
    return MulDiv(size.cx, 96, static_cast<int>(p.dpi));
}

int content_width(const Panel &p) {
    int wide = 360;
    const HDC dc = GetDC(p.window);
    if (!dc)
        return wide;
    const HGDIOBJ previous = SelectObject(dc, p.font);
    for (const auto &n : p.visible)
        wide = (std::max)(wide, text_width(dc, p, n.name + L"  " + meta_of(n)) + 28 + 20 + button_width);
    wide = (std::max)(wide, text_width(dc, p, p.link) + 34);
    wide = (std::max)(wide, text_width(dc, p, p.status) + 8);
    SelectObject(dc, previous);
    ReleaseDC(p.window, dc);
    return wide;
}

// Coloca solo si cambia, para no cerrar el aviso emergente en cada relectura.
void put(Panel &p, HWND control, bool visible, int left, int top, int width, int height) {
    if (visible) {
        const RECT want{p.area.left + gdi_engine::scale(left, p.dpi), p.area.top + gdi_engine::scale(top, p.dpi), 0,
                        0};
        RECT now{};
        GetWindowRect(control, &now);
        MapWindowPoints(nullptr, p.window, reinterpret_cast<POINT *>(&now), 2);
        const int w = gdi_engine::scale(width, p.dpi), h = gdi_engine::scale(height, p.dpi);
        if (now.left != want.left || now.top != want.top || now.right - now.left != w || now.bottom - now.top != h)
            gdi_engine::place(control, want.left, want.top, w, h);
    }
    if (((GetWindowLongPtrW(control, GWL_STYLE) & WS_VISIBLE) != 0) != visible)
        ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
}

void button_look(HWND b, const wchar_t *text, gdi_engine::Glyph glyph, bool on = false, bool show_text = true) {
    gdi_engine::ActionPresentation look;
    look.selected = on;
    look.custom_glyph = glyph;
    look.show_text = show_text;
    look.layout.icon_size = 16;
    look.layout.padding = 4;
    SetWindowTextW(b, text);
    gdi_engine::set_action_presentation(b, look);
}

// Solo mueve: el desplazamiento no vuelve a consultar Windows.
void arrange(Panel &p) {
    fit_scroll(p.window, p.anchor, p.dpi, p.area, p.wide, p.content, 32, p.bar);
    const int wide = p.wide;
    put(p, p.power, true, wide - gdi_engine::switch_width, 0, gdi_engine::switch_width, 28);
    put(p, p.scan, !p.off && p.ready, 0, 0, 32, 28);
    auto row = [&](HWND control, bool used, int left, int top, int width) {
        place_row(control, p.bar, p.area, p.dpi, p.area.left + gdi_engine::scale(left, p.dpi), top,
                  gdi_engine::scale(width, p.dpi), 28, 32, used);
    };
    for (int i = 0; i < rows; ++i) {
        const bool used = i < static_cast<int>(p.visible.size());
        const int top = used ? p.tops[i] : 0;
        row(p.line[i], used, 0, top, wide - button_width - 6);
        row(p.action[i], used, wide - button_width, top, button_width);
    }
    row(p.more, p.more_top >= 0, 0, p.more_top, 130);
    redraw_popup(p.window);
}

void refresh(Panel &p) {
    const int radio = p.radios.Read(false);
    const bool switching = radio >= 0 && p.radios.Busy();
    const bool was_off = p.off;
    p.off = radio == 0;
    if (was_off && !p.off)
        start_scan(p);
    p.networks.clear();
    p.status.clear();
    if (p.off) {
        p.scanning = false;
        p.status = switching ? L"Activando…" : L"Wi-Fi está desactivado";
    } else if (p.ready)
        read_networks(p.wlan, p.adapter, p.networks, p.status);
    else
        p.status = L"No hay adaptador Wi-Fi disponible";
    p.link = p.off || !p.ready ? std::wstring() : link_info(p.adapter);
    choose_visible(p);

    const int wide = content_width(p);
    p.labels.clear();
    p.link_top = p.status_top = p.notice_top = -1;
    int y = 34, group = -1, more_top = -1;
    int tops[rows]{};
    if (p.off || p.visible.empty()) {
        p.status_top = y;
        y += 24;
        if (!p.off && !p.link.empty()) {
            p.link_top = y;
            y += 22;
        }
    }
    for (int i = 0; i < static_cast<int>(p.visible.size()); ++i) {
        const Network &n = p.visible[i];
        const int next = n.connected ? 0 : n.profile.empty() ? 2 : 1;
        if (next != group) {
            group = next;
            p.labels.push_back({y, next == 0 ? L"Conectada" : next == 1 ? L"Guardadas" : L"Otras redes"});
            y += label_height;
        }
        tops[i] = y;
        y += row_height;
        if (n.connected && !p.link.empty()) {
            p.link_top = y;
            y += 22;
        }
    }
    if (!p.off && (p.more_count > 0 || p.expanded)) {
        more_top = y + 2;
        y += 32;
    }
    const std::wstring notice = p.scanning ? L"Buscando redes…" : p.notice;
    if (!p.off && !notice.empty()) {
        p.notice_top = y;
        y += 22;
    }
    p.wide = wide;
    p.content = y + 4;
    p.more_top = more_top;
    std::copy(std::begin(tops), std::end(tops), std::begin(p.tops));

    gdi_engine::set_toggle(p.power, p.off == switching);
    gdi_engine::set_native_enabled(p.power, radio >= 0 && !switching);
    gdi_engine::set_native_enabled(p.scan, !p.scanning);
    for (int i = 0; i < rows; ++i) {
        const bool used = i < static_cast<int>(p.visible.size());
        const std::wstring tip = used ? p.visible[i].detail : std::wstring();
        if (tip != p.tips[i]) {
            p.tips[i] = tip;
            gdi_engine::set_gdi_engine_tooltip(p.line[i], tip.c_str());
        }
        if (used) {
            const int label = p.visible[i].connected ? 2 : 1;
            if (p.labelled[i] != label) {
                p.labelled[i] = label;
                button_look(p.action[i], label == 2 ? L"Desconectar" : L"Conectar", gdi_engine::Glyph::Wifi,
                            label == 2);
            }
            const std::wstring name = p.visible[i].name + L" " + meta_of(p.visible[i]);
            wchar_t current[160]{};
            GetWindowTextW(p.line[i], current, 160);
            if (name.compare(0, 159, current) != 0)
                SetWindowTextW(p.line[i], name.c_str()); // Nombre accesible.
        }
    }
    if (more_top >= 0) {
        const auto text = p.expanded ? std::wstring(L"Ver menos") : L"Ver " + std::to_wstring(p.more_count) + L" más";
        button_look(p.more, text.c_str(), p.expanded ? gdi_engine::Glyph::ArrowUp : gdi_engine::Glyph::ArrowDown);
    }
    arrange(p);
}

void connect(Panel &p, const Network &n) {
    if (n.connected) {
        p.notice = WlanDisconnect(p.wlan, &p.adapter, nullptr) == ERROR_SUCCESS ? L"Desconectando…"
                                                                              : L"No se pudo desconectar";
    } else if (n.profile.empty()) {
        // Red nueva: Windows pide la contraseña, la app nunca la ve.
        ShellExecuteW(nullptr, L"open", L"ms-availablenetworks:", nullptr, nullptr, SW_SHOWNORMAL);
    } else {
        WLAN_CONNECTION_PARAMETERS params{};
        params.wlanConnectionMode = wlan_connection_mode_profile;
        params.strProfile = n.profile.c_str();
        params.dot11BssType = dot11_BSS_type_any;
        p.notice = WlanConnect(p.wlan, &p.adapter, &params, nullptr) == ERROR_SUCCESS ? L"Conectando…"
                                                                                    : L"No se pudo conectar";
    }
}

void load(Panel &p) {
    DWORD version = 0;
    PWLAN_INTERFACE_INFO_LIST adapters = nullptr;
    if (WlanOpenHandle(2, nullptr, &version, &p.wlan) == ERROR_SUCCESS &&
        WlanEnumInterfaces(p.wlan, nullptr, &adapters) == ERROR_SUCCESS) {
        if (adapters->dwNumberOfItems) {
            p.adapter = adapters->InterfaceInfo[0].InterfaceGuid;
            p.ready = true;
            WlanRegisterNotification(p.wlan, WLAN_NOTIFICATION_SOURCE_ACM, TRUE, wlan_event, p.window, nullptr,
                                     nullptr);
        }
        WlanFreeMemory(adapters);
    }
    p.radios.Open(p.window, changed, 0);
    if (p.radios.Read(false) != 0)
        start_scan(p);
    SetTimer(p.window, tick, 3000, nullptr);
}

bool init(HWND h, RECT r, unsigned dpi, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        p.window = h;
        p.dpi = dpi;
        p.area = r;
        auto button = [&](int id, const wchar_t *text) {
            gdi_engine::ActionPresentation look;
            const HWND b = gdi_engine::create_action_button(h, id, text, look);
            if (b)
                SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(p.font), TRUE);
            return b;
        };
        p.scan = button(scan_id, L"Buscar redes");
        button_look(p.scan, L"Buscar redes", gdi_engine::Glyph::Refresh, false, false);
        gdi_engine::set_gdi_engine_tooltip(p.scan, L"Buscar redes");
        p.power = gdi_engine::create_toggle(h, power_id, L"Wi-Fi");
        for (int i = 0; i < rows; ++i) {
            // Fila dibujada por el panel; SS_NOTIFY permite el aviso al pasar el ratón.
            p.line[i] = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_OWNERDRAW | SS_NOTIFY, 0, 0, 0, 0, h,
                                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(line_id + i)),
                                        GetModuleHandleW(nullptr), nullptr);
            p.action[i] = button(action_id + i, L"Conectar");
        }
        p.more = button(more_id, L"Ver más");
        // La ventana aparece ya; la red se consulta después de pintarla.
        p.status = L"Buscando redes…";
        p.status_top = 34;
        reveal_when_painted(h);
        PostMessageW(h, popup_load, 0, 0);
        return true;
    } catch (...) {
        return false;
    }
}

void destroy(HWND h, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    KillTimer(h, tick);
    p.bar.destroy();
    p.radios.Close();
    if (p.wlan) {
        WlanRegisterNotification(p.wlan, WLAN_NOTIFICATION_SOURCE_NONE, TRUE, nullptr, nullptr, nullptr, nullptr);
        WlanCloseHandle(p.wlan, nullptr);
    }
    p.wlan = nullptr;
}

void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        r.right = p.area.right;
        gdi_engine::DrawContext c(dc, dpi, t);
        auto text = [&](int left, int top, const std::wstring &value, COLORREF color, UINT align = DT_LEFT) {
            c.text({r.left + px(left), r.top + px(top), r.right, r.top + px(top + 20)}, value.c_str(), p.font, color,
                   align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        };
        // Encabezado centrado con su icono.
        SIZE title{};
        const HGDIOBJ previous = SelectObject(dc, p.font);
        GetTextExtentPoint32W(dc, L"Wi-Fi", 5, &title);
        SelectObject(dc, previous);
        const int start = (r.left + r.right - title.cx - px(22)) / 2;
        gdi_engine::draw(dc, start + px(8), r.top + px(14), px(16),
                         p.off ? gdi_engine::Glyph::WifiOff : gdi_engine::Glyph::Wifi, t.text, t.surface);
        c.text({start + px(22), r.top, r.right, r.top + px(28)}, L"Wi-Fi", p.font, t.text,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        const int saved = SaveDC(dc);
        if (p.bar.visible())
            IntersectClipRect(dc, r.left, r.top + px(32), r.right, r.top + px(popup_limit));
        r.top -= px(p.bar.position());
        for (const auto &label : p.labels)
            text(0, label.top, label.text, t.muted);
        if (p.status_top >= 0)
            text(0, p.status_top, p.status, t.muted, DT_CENTER);
        if (p.link_top >= 0) {
            gdi_engine::draw(dc, r.left + px(10), r.top + px(p.link_top + 10), px(12), gdi_engine::Glyph::Globe,
                             t.muted, t.surface);
            text(28, p.link_top, p.link, t.muted);
        }
        if (p.notice_top >= 0)
            text(0, p.notice_top, p.scanning ? std::wstring(L"Buscando redes…") : p.notice, t.muted);
        RestoreDC(dc, saved);
    } catch (...) {}
}

void draw_row(Panel &p, const DRAWITEMSTRUCT &d, const Network &n) {
    const auto t = gdi_engine::theme_for_window(p.window);
    auto px = [&](int v) { return gdi_engine::scale(v, p.dpi); };
    const RECT r = d.rcItem;
    gdi_engine::fill(d.hDC, r, t.surface);
    gdi_engine::DrawContext c(d.hDC, p.dpi, t);
    const int middle = (r.top + r.bottom) / 2;
    gdi_engine::draw(d.hDC, r.left + px(10), middle, px(16), gdi_engine::Glyph::Wifi,
                     n.connected ? t.accent : t.text, t.surface);
    SIZE name{}, meta{};
    const std::wstring info = meta_of(n);
    const HGDIOBJ previous = SelectObject(d.hDC, p.font);
    GetTextExtentPoint32W(d.hDC, n.name.c_str(), static_cast<int>(n.name.size()), &name);
    GetTextExtentPoint32W(d.hDC, info.c_str(), static_cast<int>(info.size()), &meta);
    SelectObject(d.hDC, previous);
    const bool lock = !n.connected && n.profile.empty() && n.secured;
    const int left = r.left + px(28);
    const int room = r.right - left - meta.cx - px(lock ? 24 : 8);
    const int used = (std::min)(static_cast<int>(name.cx), (std::max)(0, room));
    constexpr UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
    c.text({left, r.top, left + used, r.bottom}, n.name.c_str(), p.font, t.text, flags);
    const int after = left + used + px(6);
    c.text({after, r.top, r.right, r.bottom}, info.c_str(), p.font, t.muted, flags);
    if (lock)
        gdi_engine::draw(d.hDC, after + meta.cx + px(10), middle, px(12), gdi_engine::Glyph::Lock, t.muted,
                         t.surface);
}

bool message(HWND, UINT m, WPARAM w, LPARAM l, LRESULT &out, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        if (m == WM_DRAWITEM) {
            const auto &d = *reinterpret_cast<const DRAWITEMSTRUCT *>(l);
            const int i = static_cast<int>(d.CtlID) - line_id;
            if (i < 0 || i >= static_cast<int>(p.visible.size()))
                return false;
            gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) { draw_row(p, item, p.visible[i]); });
            out = TRUE;
            return true;
        }
        if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
            const int id = LOWORD(w);
            if (id == power_id)
                p.radios.Toggle(false); // false: radio Wi-Fi.
            else if (id == scan_id)
                start_scan(p);
            else if (id == more_id)
                p.expanded = !p.expanded;
            else if (id >= action_id && id - action_id < static_cast<int>(p.visible.size()))
                connect(p, p.visible[id - action_id]);
            else
                return false;
        } else if (popup_scrolled(m, w, l, p.bar)) {
            arrange(p);
            out = 0;
            return true;
        } else if (m == wlan_changed) {
            if (w == wlan_notification_acm_scan_complete)
                p.scanning = false;
            else if (w == wlan_notification_acm_scan_fail) {
                p.scanning = false;
                p.notice = L"No se pudo buscar redes";
            } else if (w == wlan_notification_acm_connection_attempt_fail)
                p.notice = L"No se pudo conectar";
            else if (w == wlan_notification_acm_connection_complete || w == wlan_notification_acm_disconnected)
                p.notice.clear();
        } else if (m == WM_TIMER && w == tick) {
            // Por si Windows no avisa del fin de la búsqueda.
            if (p.scanning && GetTickCount64() - p.scan_started > scan_timeout_ms)
                p.scanning = false;
        } else if (m == popup_load) {
            load(p);
        } else if (m != changed)
            return false;
        refresh(p);
        out = 0;
        return true;
    } catch (...) {
        return false;
    }
}
} // namespace

void show(HWND anchor, HFONT font) {
    Panel p;
    p.anchor = anchor;
    p.font = font;
    gdi_engine::PopupPanelConfig config;
    config.title = L"Wi-Fi";
    config.width = 360;
    config.height = 120; // inicial pequeño: abre hacia abajo y luego se ajusta
    config.prefer_above = false;
    config.context = &p;
    config.initialize = init;
    config.destroy = destroy;
    config.paint = paint;
    config.message = message;
    gdi_engine::show_popup_panel(anchor, config);
}
} // namespace wifi_popup
