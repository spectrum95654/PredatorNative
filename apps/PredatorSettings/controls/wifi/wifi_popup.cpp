#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "wifi_popup.hpp"
#include "ui/dark_ui.hpp"
#include "controls/connectivity/radio/radio.hpp"
#include "../popup_fit.hpp"
#include <GDIControls.hpp>
#include <GDINativeHost.hpp>
#include <GDIPopup.hpp>
#include <GDIVisualMetrics.hpp>
#include <wlanapi.h>
#include <shellapi.h>
#include <algorithm>
#include <string>
#include <vector>

namespace wifi_popup {
namespace {
constexpr UINT changed = WM_APP + 197;
constexpr int power_id = 3, scan_id = 4, row_id = 10, shown = 6;
constexpr UINT_PTR tick = 1;

struct Network {
    std::wstring name, profile, detail;
    DOT11_SSID ssid{};
    int quality = 0;
    bool connected = false, secured = false;
};

struct Panel {
    HFONT font{};
    HWND anchor{}, window{}, power{}, scan{}, action[shown]{};
    int labelled[shown]{}, bottom = 0;
    RECT area{};
    unsigned dpi = 96;
    HANDLE wlan{};
    GUID adapter{};
    bool ready = false, off = false;
    ::Radios::Session radios;
    std::vector<Network> networks;
    std::wstring status, notice, link; // link: IP and speeds of the adapter.
};

bool same(const DOT11_SSID &a, const DOT11_SSID &b) {
    return a.uSSIDLength == b.uSSIDLength && !memcmp(a.ucSSID, b.ucSSID, a.uSSIDLength);
}

std::wstring text_of(const DOT11_SSID &s) {
    wchar_t out[64]{};
    MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<const char *>(s.ucSSID), static_cast<int>(s.uSSIDLength), out, 63);
    return out;
}

std::wstring security(const WLAN_AVAILABLE_NETWORK &n) {
    if (!n.bSecurityEnabled)
        return L"Abierta";
    switch (static_cast<int>(n.dot11DefaultAuthAlgorithm)) {
    case 3: case 4: return L"WPA";
    case 6: case 7: return L"WPA2";
    case 8: case 9: case 11: return L"WPA3";
    default: return L"Protegida";
    }
}

std::wstring link_info(const GUID &adapter) {
    NET_LUID luid{};
    if (ConvertInterfaceGuidToLuid(&adapter, &luid) != NO_ERROR)
        return {};
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG size = 16 * 1024;
    std::vector<unsigned char> bytes(size);
    auto *head = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(bytes.data());
    ULONG error = GetAdaptersAddresses(AF_INET, flags, nullptr, head, &size);
    if (error == ERROR_BUFFER_OVERFLOW) {
        bytes.resize(size);
        head = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(bytes.data());
        error = GetAdaptersAddresses(AF_INET, flags, nullptr, head, &size);
    }
    for (auto a = error == NO_ERROR ? head : nullptr; a; a = a->Next) {
        if (a->Luid.Value != luid.Value || a->OperStatus != IfOperStatusUp || !a->FirstUnicastAddress)
            continue;
        wchar_t ip[INET_ADDRSTRLEN]{};
        const auto *v = reinterpret_cast<const sockaddr_in *>(a->FirstUnicastAddress->Address.lpSockaddr);
        if (!InetNtopW(AF_INET, &v->sin_addr, ip, INET_ADDRSTRLEN))
            break;
        std::wstring out = std::wstring(L"IP ") + ip;
        MIB_IF_ROW2 row{};
        row.InterfaceLuid = luid;
        if (GetIfEntry2(&row) == NO_ERROR)
            out += L" · ↓ " + std::to_wstring(row.ReceiveLinkSpeed / 1000000) + L" Mbps · ↑ " +
                   std::to_wstring(row.TransmitLinkSpeed / 1000000) + L" Mbps";
        return out;
    }
    return {};
}

// Frequency, channel, band, level and generation of one access point.
std::wstring radio_detail(const WLAN_BSS_ENTRY &b) {
    const int mhz = static_cast<int>(b.ulChCenterFrequency / 1000);
    const int channel = mhz == 2484 ? 14 : mhz == 5935 ? 2 : mhz < 2500 ? (mhz - 2407) / 5
                        : mhz < 5925 ? (mhz - 5000) / 5 : (mhz - 5950) / 5;
    std::wstring out = mhz < 2500 ? L"2,4 GHz" : mhz < 5925 ? L"5 GHz" : L"6 GHz";
    out += L" · canal " + std::to_wstring(channel) + L" · " + std::to_wstring(mhz) + L" MHz · " +
           std::to_wstring(b.lRssi) + L" dBm";
    switch (static_cast<int>(b.dot11BssPhyType)) {
    case 7: out += L" · Wi-Fi 4"; break;
    case 8: out += L" · Wi-Fi 5"; break;
    case 10: out += L" · Wi-Fi 6"; break;
    case 11: out += L" · Wi-Fi 7"; break;
    }
    return out;
}

void read_networks(Panel &p) {
    p.networks.clear();
    p.status.clear();
    if (!p.ready) {
        p.status = L"No hay adaptador Wi-Fi disponible";
        return;
    }
    PWLAN_AVAILABLE_NETWORK_LIST list = nullptr;
    const DWORD error = WlanGetAvailableNetworkList(p.wlan, &p.adapter, 0, nullptr, &list);
    if (error != ERROR_SUCCESS) {
        p.status = error == ERROR_ACCESS_DENIED ? L"Activa la ubicación de Windows para ver las redes"
                                                : L"No se pudo leer la lista de redes";
        return;
    }
    PWLAN_BSS_LIST bss = nullptr;
    if (WlanGetNetworkBssList(p.wlan, &p.adapter, nullptr, dot11_BSS_type_any, FALSE, nullptr, &bss) != ERROR_SUCCESS)
        bss = nullptr;
    PWLAN_CONNECTION_ATTRIBUTES link = nullptr;
    DWORD size = 0;
    if (WlanQueryInterface(p.wlan, &p.adapter, wlan_intf_opcode_current_connection, nullptr, &size,
                           reinterpret_cast<PVOID *>(&link), nullptr) != ERROR_SUCCESS)
        link = nullptr;
    for (DWORD i = 0; i < list->dwNumberOfItems; ++i) {
        const auto &n = list->Network[i];
        if (!n.dot11Ssid.uSSIDLength)
            continue;
        const bool connected = (n.dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) != 0;
        auto found = std::find_if(p.networks.begin(), p.networks.end(),
                                  [&](const Network &x) { return same(x.ssid, n.dot11Ssid); });
        if (found == p.networks.end())
            found = p.networks.insert(found, Network{text_of(n.dot11Ssid), L"", L"", n.dot11Ssid});
        Network &item = *found;
        item.connected = item.connected || connected;
        item.secured = item.secured || n.bSecurityEnabled;
        item.quality = (std::max)(item.quality, static_cast<int>(n.wlanSignalQuality));
        if (n.strProfileName[0])
            item.profile = n.strProfileName;
        // The access point in use, or else the strongest one with this name.
        const WLAN_BSS_ENTRY *best = nullptr;
        for (DWORD j = 0; bss && j < bss->dwNumberOfItems; ++j) {
            const auto &b = bss->wlanBssEntries[j];
            if (!same(b.dot11Ssid, n.dot11Ssid))
                continue;
            if (item.connected && link &&
                !memcmp(b.dot11Bssid, link->wlanAssociationAttributes.dot11Bssid, sizeof(b.dot11Bssid))) {
                best = &b;
                break;
            }
            if (!best || b.lRssi > best->lRssi)
                best = &b;
        }
        item.detail = security(n) + (best ? L" · " + radio_detail(*best) : L"");
    }
    if (link)
        WlanFreeMemory(link);
    if (bss)
        WlanFreeMemory(bss);
    WlanFreeMemory(list);
    std::stable_sort(p.networks.begin(), p.networks.end(), [](const Network &a, const Network &b) {
        if (a.connected != b.connected)
            return a.connected;
        if (a.profile.empty() != b.profile.empty())
            return b.profile.empty();
        return a.quality > b.quality;
    });
    if (p.networks.size() > shown)
        p.networks.resize(shown);
}

// The connected network is listed first and has one more line, for its IP and speeds.
bool linked(const Panel &p) {
    return !p.link.empty() && !p.networks.empty() && p.networks[0].connected;
}

int row_top(const Panel &p, int i) {
    return 34 + i * 46 + (i > 0 && linked(p) ? 22 : 0);
}

std::wstring title_of(const Network &n) {
    return n.name + L"  " + std::to_wstring(n.quality) + L" %" +
           (n.connected ? L"  · Conectada" : n.profile.empty() ? L"" : L"  · Guardada");
}

// Ancho según el texto más largo.
int content_width(const Panel &p) {
    int wide = 360;
    const HDC dc = GetDC(p.window);
    if (!dc)
        return wide;
    const HGDIOBJ previous = SelectObject(dc, p.font);
    auto fit = [&](const std::wstring &value, int rest) {
        SIZE size{};
        GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(value.size()), &size);
        wide = (std::max)(wide, static_cast<int>(MulDiv(size.cx, 96, static_cast<int>(p.dpi))) + rest);
    };
    for (const auto &n : p.networks) {
        fit(title_of(n), 28 + 44);
        fit(n.detail, 30);
    }
    fit(p.link, 30);
    fit(p.status, 0);
    fit(p.notice, 140);
    SelectObject(dc, previous);
    ReleaseDC(p.window, dc);
    return wide;
}

void icon_button(HWND b, const wchar_t *name, bool on) {
    gdi_engine::ActionPresentation look;
    look.selected = on;
    look.custom_glyph = gdi_engine::Glyph::Wifi;
    look.show_text = false;
    look.layout.icon_size = 16;
    look.layout.padding = 4;
    SetWindowTextW(b, name); // Nombre accesible.
    gdi_engine::set_action_presentation(b, look);
    gdi_engine::set_gdi_engine_tooltip(b, name);
}

void refresh(Panel &p) {
    const int radio = p.radios.Read(false);
    const bool switching = radio >= 0 && p.radios.Busy();
    p.off = radio == 0;
    if (p.off) {
        p.networks.clear();
        p.status = switching ? L"Activando…" : L"Wi-Fi está desactivado";
    } else
        read_networks(p);
    p.link = p.off || !p.ready ? std::wstring() : link_info(p.adapter);
    const int count = static_cast<int>(p.networks.size());
    const int end = count ? 34 + count * 46 + (linked(p) ? 22 : 0) : 58 + (p.link.empty() ? 0 : 22);
    p.bottom = end + 4;
    fit_popup(p.window, p.anchor, p.dpi, p.area, content_width(p), p.off ? 64 : p.bottom + 30);
    auto px = [&](int n) { return gdi_engine::scale(n, p.dpi); };
    auto put = [&](HWND b, bool visible, int right, int top, int width) {
        gdi_engine::place(b, p.area.right - px(right + width), p.area.top + px(top), px(width), px(28));
        ShowWindow(b, visible ? SW_SHOW : SW_HIDE);
    };
    put(p.power, true, 0, 0, gdi_engine::switch_width);
    gdi_engine::set_toggle(p.power, p.off == switching);
    gdi_engine::set_native_enabled(p.power, radio >= 0 && !switching);
    for (int i = 0; i < shown; ++i) {
        const bool used = i < count;
        const int label = used && p.networks[i].connected ? 2 : 1;
        if (p.labelled[i] != label) {
            p.labelled[i] = label;
            icon_button(p.action[i], label == 2 ? L"Desconectar" : L"Conectar", label == 2);
        }
        put(p.action[i], used, 0, row_top(p, i) + 8, 34);
    }
    put(p.scan, p.ready && !p.off, 0, p.bottom, 130);
    InvalidateRect(p.window, nullptr, FALSE);
}

void connect(Panel &p, const Network &n) {
    if (n.connected) {
        p.notice = WlanDisconnect(p.wlan, &p.adapter, nullptr) == ERROR_SUCCESS ? L"Desconectando…"
                                                                              : L"No se pudo desconectar";
    } else if (n.profile.empty()) {
        // New network: Windows asks for the password, the app never sees it.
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

bool init(HWND h, RECT r, unsigned dpi, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        p.window = h;
        p.dpi = dpi;
        p.area = r;
        auto button = [&](int id, const wchar_t *text, gdi_engine::Glyph glyph) {
            gdi_engine::ActionPresentation look;
            look.custom_glyph = glyph;
            look.layout.icon_size = 16;
            look.layout.padding = 4;
            const HWND b = gdi_engine::create_action_button(h, id, text, look);
            if (b)
                SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(p.font), TRUE);
            return b;
        };
        p.power = gdi_engine::create_toggle(h, power_id, L"Wi-Fi");
        for (int i = 0; i < shown; ++i)
            p.action[i] = button(row_id + i, L"Conectar", gdi_engine::Glyph::Wifi);
        p.scan = button(scan_id, L"Buscar redes", gdi_engine::Glyph::Search);
        DWORD version = 0;
        PWLAN_INTERFACE_INFO_LIST adapters = nullptr;
        if (WlanOpenHandle(2, nullptr, &version, &p.wlan) == ERROR_SUCCESS &&
            WlanEnumInterfaces(p.wlan, nullptr, &adapters) == ERROR_SUCCESS) {
            if (adapters->dwNumberOfItems) {
                p.adapter = adapters->InterfaceInfo[0].InterfaceGuid;
                p.ready = true;
                WlanScan(p.wlan, &p.adapter, nullptr, nullptr, nullptr);
            }
            WlanFreeMemory(adapters);
        }
        p.radios.Open(h, changed, 0);
        SetTimer(h, tick, 3000, nullptr);
        refresh(p);
        return true;
    } catch (...) {
        return false;
    }
}

void destroy(HWND h, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    KillTimer(h, tick);
    p.radios.Close();
    if (p.wlan)
        WlanCloseHandle(p.wlan, nullptr);
    p.wlan = nullptr;
}

void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        gdi_engine::DrawContext c(dc, dpi, t);
        auto text = [&](int left, int top, int right_gap, const std::wstring &value, COLORREF color,
                        UINT align = DT_LEFT) {
            c.text({r.left + px(left), r.top + px(top), r.right - px(right_gap), r.top + px(top + 22)},
                   value.c_str(), p.font, color,
                   align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        };
        auto icon = [&](int top, int size, gdi_engine::Glyph glyph, COLORREF color) {
            gdi_engine::draw(dc, r.left + px(10), r.top + px(top), px(size), glyph, color, t.surface);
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
        if (p.off) {
            text(0, 34, 0, p.status, t.muted, DT_CENTER);
            return;
        }
        for (int i = 0; i < static_cast<int>(p.networks.size()); ++i) {
            const Network &n = p.networks[i];
            const int top = row_top(p, i);
            icon(top + 11, 16, gdi_engine::Glyph::Wifi, n.connected ? t.accent : t.text);
            text(28, top, 44, title_of(n), t.text);
            icon(top + 33, 12, n.secured ? gdi_engine::Glyph::Lock : gdi_engine::Glyph::Unlock, t.muted);
            text(28, top + 22, 40, n.detail, t.muted);
        }
        if (linked(p)) {
            icon(34 + 55, 12, gdi_engine::Glyph::Globe, t.muted);
            text(28, 78, 0, p.link, t.text);
        } else if (p.networks.empty()) {
            text(0, 34, 0, p.status, t.muted);
            // Sin lista (ubicación desactivada) se siguen mostrando IP y velocidades.
            text(0, 56, 0, p.link, t.text);
        }
        text(0, p.bottom + 3, 136, p.notice, t.muted);
    } catch (...) {}
}

bool message(HWND, UINT m, WPARAM w, LPARAM, LRESULT &out, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
            const int id = LOWORD(w);
            if (id == power_id)
                p.radios.Toggle(false); // false selects the Wi-Fi radio.
            else if (id == scan_id && p.ready) {
                WlanScan(p.wlan, &p.adapter, nullptr, nullptr, nullptr);
                p.notice = L"Buscando…";
            } else if (id >= row_id && id - row_id < static_cast<int>(p.networks.size()))
                connect(p, p.networks[id - row_id]);
            else
                return false;
        } else if (m == WM_TIMER && w == tick)
            p.notice.clear();
        else if (m != changed)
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
