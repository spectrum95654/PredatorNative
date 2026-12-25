#pragma once
#ifdef PREDATOR_NEXUS_SHARED
#include <controls/DeviceInventory.hpp>
#include <nexus/ui/devices_panel.hpp>
namespace devices_panel {
inline void show(HWND anchor,Audio::Session &audio,HFONT font){device_inventory::Provider provider(audio);nexus::ui::devices::show(anchor,provider,font);}
}
#else
// Only instantiated while the user opens the floating Devices panel.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "dark_ui.hpp"
#include "controls/Audio.h"
#include <GDIPopup.hpp>
#include <GDIGrid.hpp>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <bluetoothapis.h>
#include <atomic>
#include <set>
#include <vector>
#include <map>
#include <algorithm>
#include <cwctype>
#include <cstring>

namespace devices_panel {
struct Item {
    std::wstring key, title, detail, port, manufacturer, driver, instance;
};

struct Category {
    const wchar_t *title;
    gdi_engine::Glyph icon;
    std::vector<Item> items;
};

inline bool begins(const std::wstring &s, const wchar_t *p) {
    return s.rfind(p, 0) == 0;
}

inline std::wstring upper(std::wstring s) {
    for (auto &c : s)
        c = static_cast<wchar_t>(towupper(c));
    return s;
}

inline std::wstring property(HDEVINFO list, SP_DEVINFO_DATA &dev, DWORD key) {
    wchar_t b[1024]{};
    DWORD type = 0;
    return SetupDiGetDeviceRegistryPropertyW(list, &dev, key, &type, reinterpret_cast<PBYTE>(b),
                                             sizeof(b) - sizeof(wchar_t), nullptr) &&
                   type == REG_SZ
               ? std::wstring(b)
               : L"";
}

inline std::wstring regstr(HKEY key, const wchar_t *name) {
    wchar_t b[512]{};
    DWORD size = sizeof(b) - sizeof(wchar_t), type = 0;
    return key != INVALID_HANDLE_VALUE &&
                   RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE *>(b), &size) ==
                       ERROR_SUCCESS &&
                   type == REG_SZ
               ? std::wstring(b)
               : L"";
}

inline bool com_name(const std::wstring &name) {
    if (name.size() < 4 || !begins(upper(name), L"COM"))
        return false;
    return std::all_of(name.begin() + 3, name.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; });
}

inline std::wstring driver_version(HDEVINFO list, SP_DEVINFO_DATA &dev) {
    auto key = SetupDiOpenDevRegKey(list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_QUERY_VALUE);
    if (key == INVALID_HANDLE_VALUE)
        return {};
    auto v = regstr(key, L"DriverVersion");
    RegCloseKey(key);
    return v;
}

struct PnpList {
    HDEVINFO h = INVALID_HANDLE_VALUE;

    ~PnpList() {
        if (h != INVALID_HANDLE_VALUE)
            SetupDiDestroyDeviceInfoList(h);
    }
};

inline void pnp(std::vector<Category> &groups) {
    PnpList list{SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES)};
    if (list.h == INVALID_HANDLE_VALUE)
        return;
    std::vector<Item> usb;
    std::vector<std::wstring> serial_ids;
    for (DWORD i = 0;; ++i) {
        SP_DEVINFO_DATA dev{sizeof(dev)};
        if (!SetupDiEnumDeviceInfo(list.h, i, &dev))
            break;
        wchar_t idbuf[1024]{};
        if (!SetupDiGetDeviceInstanceIdW(list.h, &dev, idbuf, 1024, nullptr))
            continue;
        std::wstring instance = idbuf, id = upper(instance), cls = property(list.h, dev, SPDRP_CLASS);
        auto name = property(list.h, dev, SPDRP_FRIENDLYNAME);
        if (name.empty())
            name = property(list.h, dev, SPDRP_DEVICEDESC);
        if (name.empty())
            name = instance;
        auto reg = SetupDiOpenDevRegKey(list.h, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_QUERY_VALUE);
        auto port = regstr(reg, L"PortName");
        if (reg != INVALID_HANDLE_VALUE)
            RegCloseKey(reg);
        const bool serial = com_name(port);
        const bool isusb = begins(id, L"USB\\VID_") && id.find(L"&MI_") == std::wstring::npos;
        if (upper(property(list.h, dev, SPDRP_SERVICE)) == L"USB4DEVICEROUTER") {
            DEVINST parent{};
            wchar_t service[128]{};
            ULONG bytes = sizeof(service), kind = 0;
            if (CM_Get_Parent(&parent, dev.DevInst, 0) == CR_SUCCESS &&
                CM_Get_DevNode_Registry_PropertyW(parent, CM_DRP_SERVICE, &kind, service, &bytes, 0) ==
                    CR_SUCCESS &&
                kind == REG_SZ && upper(service) == L"USB4DEVICEROUTER") {
                groups[7].items.push_back({instance, name, L"Router USB4 / Thunderbolt", L"",
                                           property(list.h, dev, SPDRP_MFG), driver_version(list.h, dev),
                                           instance});
            }
            continue;
        }
        // Only actual present nodes; no USB controller/root hub advertised as an attached device.
        if (!serial && !isusb)
            continue;
        Item item{instance,
                  name,
                  serial ? port : L"USB",
                  port,
                  property(list.h, dev, SPDRP_MFG),
                  driver_version(list.h, dev),
                  instance};
        if (serial) {
            item.title = port + L" · " + name;
            groups[0].items.push_back(item);
            serial_ids.push_back(id);
            DEVINST parent = dev.DevInst;
            for (int k = 0; k < 4; ++k) {
                DEVINST next{};
                if (CM_Get_Parent(&next, parent, 0) != CR_SUCCESS)
                    break;
                parent = next;
                wchar_t parentid[MAX_DEVICE_ID_LEN]{};
                if (CM_Get_Device_IDW(parent, parentid, MAX_DEVICE_ID_LEN, 0) == CR_SUCCESS)
                    serial_ids.push_back(upper(parentid));
            }
        } else
            usb.push_back(std::move(item));
    }
    for (auto &item : usb)
        if (std::find(serial_ids.begin(), serial_ids.end(), upper(item.instance)) == serial_ids.end())
            groups[1].items.push_back(std::move(item));
}

inline void bluetooth(Category &group) {
    BLUETOOTH_DEVICE_SEARCH_PARAMS search{sizeof(search)};
    search.fReturnConnected = TRUE;
    BLUETOOTH_DEVICE_INFO info{sizeof(info)};
    auto h = BluetoothFindFirstDevice(&search, &info);
    if (!h)
        return;
    do {
        if (info.fConnected) {
            wchar_t id[40]{};
            swprintf_s(id, L"%012llX", static_cast<unsigned long long>(info.Address.ullLong));
            group.items.push_back(
                {id, info.szName[0] ? info.szName : L"Bluetooth", L"Conectado", L"", L"", L"", id});
        }
        info.dwSize = sizeof(info);
    } while (BluetoothFindNextDevice(h, &info));
    BluetoothFindDeviceClose(h);
}

inline void displays(Category &group) {
    for (DWORD i = 0;; ++i) {
        DISPLAY_DEVICEW adapter{sizeof(adapter)};
        if (!EnumDisplayDevicesW(nullptr, i, &adapter, 0))
            break;
        if (!(adapter.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) ||
            (adapter.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER))
            continue;
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        std::wstring detail;
        if (EnumDisplaySettingsW(adapter.DeviceName, ENUM_CURRENT_SETTINGS, &dm))
            detail = std::to_wstring(dm.dmPelsWidth) + L" × " + std::to_wstring(dm.dmPelsHeight) + L" · " +
                     std::to_wstring(dm.dmDisplayFrequency) + L" Hz";
        for (DWORD j = 0;; ++j) {
            DISPLAY_DEVICEW mon{sizeof(mon)};
            if (!EnumDisplayDevicesW(adapter.DeviceName, j, &mon, EDD_GET_DEVICE_INTERFACE_NAME))
                break;
            if (!(mon.StateFlags & DISPLAY_DEVICE_ACTIVE))
                continue;
            group.items.push_back({mon.DeviceID, mon.DeviceString, detail, L"", L"", L"", mon.DeviceID});
        }
    }
}

inline void storage(Category &group) {
    DWORD mask = GetLogicalDrives();
    for (unsigned i = 0; i < 26; ++i)
        if (mask & (1u << i)) {
            wchar_t root[] = {static_cast<wchar_t>(L'A' + i), L':', L'\\', 0};
            auto type = GetDriveTypeW(root);
            if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE && type != DRIVE_CDROM)
                continue;
            std::wstring name = root;
            group.items.push_back({root, name,
                                   type == DRIVE_REMOVABLE ? L"Extraíble"
                                   : type == DRIVE_CDROM   ? L"Óptica"
                                                           : L"Unidad fija"});
        }
}

inline std::wstring rate_text(ULONG64 speed) {
    if (!speed || speed == ~ULONG64(0))
        return L"—";
    wchar_t b[48]{};
    if (speed >= 1000000000ull)
        swprintf_s(b, L"%.2f Gbps", double(speed) / 1e9);
    else
        swprintf_s(b, L"%.1f Mbps", double(speed) / 1e6);
    return b;
}

inline void network(Category &group, std::wstring &net_name, std::wstring &net_ip, std::wstring &net_rx,
                    std::wstring &net_tx) {
    net_name = L"Sin conexión de red";
    net_ip = net_rx = net_tx = L"—";
    ULONG best = ~ULONG(0);
    bool best_gateway = false;
    ULONG size = 0;
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER |
                        GAA_FLAG_INCLUDE_GATEWAYS;
    GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, nullptr, &size);
    if (!size || size > 8 * 1024 * 1024)
        return;
    std::vector<unsigned char> bytes(size);
    auto *head = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(bytes.data());
    if (GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, head, &size) != NO_ERROR)
        return;
    for (auto a = head; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
            continue;
        std::wstring name = a->FriendlyName ? a->FriendlyName : L"Adaptador de red";
        std::wstring ip = L"—";
        for (auto u = a->FirstUnicastAddress; u; u = u->Next) {
            if (u->Address.lpSockaddr && u->Address.lpSockaddr->sa_family == AF_INET) {
                wchar_t b[INET_ADDRSTRLEN]{};
                auto *v = reinterpret_cast<const sockaddr_in *>(u->Address.lpSockaddr);
                if (InetNtopW(AF_INET, &v->sin_addr, b, INET_ADDRSTRLEN)) {
                    ip = b;
                    break;
                }
            }
        }
        group.items.push_back({name, name, ip == L"—" ? L"Conectado" : ip});
        if (a->IfType != IF_TYPE_IEEE80211 && a->IfType != IF_TYPE_ETHERNET_CSMACD)
            continue;
        const bool gateway = a->FirstGatewayAddress != nullptr;
        if (ip == L"—")
            continue;
        if ((best_gateway && !gateway) || (gateway == best_gateway && a->Ipv4Metric >= best))
            continue;
        MIB_IF_ROW2 row{};
        row.InterfaceLuid = a->Luid;
        const bool ok = GetIfEntry2(&row) == NO_ERROR;
        best = a->Ipv4Metric;
        best_gateway = gateway;
        net_name = a->IfType == IF_TYPE_IEEE80211 ? L"Wi-Fi" : L"Ethernet";
        net_ip = ip;
        net_rx = rate_text(ok ? row.ReceiveLinkSpeed : a->ReceiveLinkSpeed);
        net_tx = rate_text(ok ? row.TransmitLinkSpeed : a->TransmitLinkSpeed);
    }
}

struct Panel {
    Audio::Session &audio;
    HFONT font{};
    HWND grid{}, window{};
    HCMNOTIFICATION notification{}, interfaces{};
    HANDLE network_notification{}, address_notification{};
    std::wstring net_name = L"Sin conexión de red", net_ip = L"—", net_rx = L"—", net_tx = L"—";
    std::atomic<bool> pending{false};
    std::atomic<HWND> receiver{nullptr};
    static constexpr UINT changed = WM_APP + 194;
    std::vector<Category> groups{{L"Puertos COM", gdi_engine::Glyph::Terminal, {}},
                                 {L"USB", gdi_engine::Glyph::Usb, {}},
                                 {L"Bluetooth", gdi_engine::Glyph::Bluetooth, {}},
                                 {L"Pantallas", gdi_engine::Glyph::System, {}},
                                 {L"Audio", gdi_engine::Glyph::Activity, {}},
                                 {L"Red", gdi_engine::Glyph::Ethernet, {}},
                                 {L"Almacenamiento", gdi_engine::Glyph::Drive, {}},
                                 {L"USB4 / Thunderbolt", gdi_engine::Glyph::Usb, {}}};
    std::set<std::wstring, std::less<>> expanded{L"Puertos COM"};

    struct Row {
        int group, item, detail;
    };

    std::vector<Row> rows;

    explicit Panel(Audio::Session &a, HFONT f) : audio(a), font(f) {}

    void rebuild() {
        rows.clear();
        for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
            auto &g = groups[i];
            if (g.items.empty())
                continue;
            rows.push_back({i, -1, -1});
            if (!expanded.count(g.title))
                continue;
            for (int j = 0; j < static_cast<int>(g.items.size()); ++j) {
                auto &a = g.items[j];
                rows.push_back({i, j, -1});
                if (expanded.count(a.key)) {
                    if (!a.manufacturer.empty())
                        rows.push_back({i, j, 0});
                    if (!a.driver.empty())
                        rows.push_back({i, j, 1});
                    if (!a.instance.empty())
                        rows.push_back({i, j, 2});
                }
            }
        }
    }

    void refresh() {
        for (auto &g : groups)
            g.items.clear();
        pnp(groups);
        bluetooth(groups[2]);
        displays(groups[3]);
        for (auto &a : audio.Devices())
            groups[4].items.push_back({a.id, a.name, L"Salida de audio"});
        for (auto &a : audio.Inputs())
            groups[4].items.push_back({a.id, a.name, L"Entrada de audio"});
        network(groups[5], net_name, net_ip, net_rx, net_tx);
        storage(groups[6]);
        for (auto &g : groups)
            std::sort(g.items.begin(), g.items.end(),
                      [](const Item &a, const Item &b) { return a.title < b.title; });
        rebuild();
        if (grid) {
            gdi_engine::grid_set_rows(grid, static_cast<int>(rows.size()));
            InvalidateRect(window, nullptr, FALSE);
        }
    }

    void notify() noexcept {
        auto h = receiver.load();
        if (h && !pending.exchange(true)) {
            if (!PostMessageW(h, changed, 0, 0))
                pending = false;
        }
    }

    static DWORD CALLBACK pnp_event(HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION, PCM_NOTIFY_EVENT_DATA,
                                    DWORD) {
        static_cast<Panel *>(context)->notify();
        return ERROR_SUCCESS;
    }

    static void CALLBACK net_event(PVOID context, PMIB_IPINTERFACE_ROW, MIB_NOTIFICATION_TYPE) {
        static_cast<Panel *>(context)->notify();
    }

    static void CALLBACK address_event(PVOID context, PMIB_UNICASTIPADDRESS_ROW, MIB_NOTIFICATION_TYPE) {
        static_cast<Panel *>(context)->notify();
    }

    template <gdi_engine::Glyph G> static void glyph(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
        gdi_engine::draw(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, r.right - r.left, G, ink, paper);
    }

    template <gdi_engine::PredatorGlyph G>
    static void pred_glyph(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
        gdi_engine::draw_predator(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, r.right - r.left, G,
                                  ink, paper);
    }

    static gdi_engine::GridCellVisual visual(void *p, int row, int col) noexcept {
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

    static void text(void *p, int row, int col, wchar_t *buf, int capacity) noexcept {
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

    static gdi_engine::GridTreeNode tree(void *p, int row) noexcept {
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

    static int toggle(void *p, int row) noexcept {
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

    const Item *selected() const {
        int n = gdi_engine::grid_selection(grid);
        if (n < 0 || n >= static_cast<int>(rows.size()))
            return nullptr;
        auto r = rows[n];
        return r.item < 0 ? nullptr : &groups[r.group].items[r.item];
    }

    static bool init(HWND h, RECT r, unsigned dpi, void *p) noexcept {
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

    static void destroy(HWND, void *p) noexcept {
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

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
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

    static bool message(HWND, UINT m, WPARAM, LPARAM, LRESULT &out, void *p) noexcept {
        auto &s = *static_cast<Panel *>(p);
        try {
            if (m == changed || m == WM_DEVICECHANGE || m == WM_DISPLAYCHANGE) {
                s.pending = false;
                s.audio.RefreshDevices();
                s.refresh();
                out = 0;
                return true;
            }
        } catch (...) {
            return false;
        }
        return false;
    }
};

inline void show(HWND anchor, Audio::Session &audio, HFONT font) {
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
}

#endif
