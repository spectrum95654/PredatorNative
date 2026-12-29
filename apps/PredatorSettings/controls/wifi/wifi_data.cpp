#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "wifi_data.hpp"
#include "wifi_popup.hpp"
#include <algorithm>

namespace wifi_popup {
namespace {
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
} // namespace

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

void read_networks(HANDLE wlan, const GUID &adapter, std::vector<Network> &networks, std::wstring &status) {
    networks.clear();
    status.clear();
    PWLAN_AVAILABLE_NETWORK_LIST list = nullptr;
    const DWORD error = WlanGetAvailableNetworkList(wlan, &adapter, 0, nullptr, &list);
    if (error != ERROR_SUCCESS) {
        status = error == ERROR_ACCESS_DENIED ? L"Activa la ubicación de Windows para ver las redes"
                                                : L"No se pudo leer la lista de redes";
        return;
    }
    PWLAN_BSS_LIST bss = nullptr;
    if (WlanGetNetworkBssList(wlan, &adapter, nullptr, dot11_BSS_type_any, FALSE, nullptr, &bss) != ERROR_SUCCESS)
        bss = nullptr;
    PWLAN_CONNECTION_ATTRIBUTES link = nullptr;
    DWORD size = 0;
    if (WlanQueryInterface(wlan, &adapter, wlan_intf_opcode_current_connection, nullptr, &size,
                           reinterpret_cast<PVOID *>(&link), nullptr) != ERROR_SUCCESS)
        link = nullptr;
    for (DWORD i = 0; i < list->dwNumberOfItems; ++i) {
        const auto &n = list->Network[i];
        if (!n.dot11Ssid.uSSIDLength)
            continue;
        const bool connected = (n.dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) != 0;
        auto found = std::find_if(networks.begin(), networks.end(),
                                  [&](const Network &x) { return same(x.ssid, n.dot11Ssid); });
        if (found == networks.end())
            found = networks.insert(found, Network{text_of(n.dot11Ssid), L"", L"", L"", n.dot11Ssid});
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
        const auto radio = best ? radio_detail(*best) : std::wstring();
        item.band = radio.substr(0, radio.find(L" ·"));
        item.detail = security(n) + (radio.empty() ? L"" : L" · " + radio);
    }
    if (link)
        WlanFreeMemory(link);
    if (bss)
        WlanFreeMemory(bss);
    WlanFreeMemory(list);
    std::stable_sort(networks.begin(), networks.end(), [](const Network &a, const Network &b) {
        if (a.connected != b.connected)
            return a.connected;
        if (a.profile.empty() != b.profile.empty())
            return b.profile.empty();
        return a.quality > b.quality;
    });
}
} // namespace wifi_popup

namespace wifi_popup {
std::wstring link_summary(const GUID &adapter) {
    HANDLE wlan{};
    DWORD version = 0;
    if (WlanOpenHandle(2, nullptr, &version, &wlan) != ERROR_SUCCESS)
        return {};
    PWLAN_CONNECTION_ATTRIBUTES link = nullptr;
    DWORD size = 0;
    const DWORD error = WlanQueryInterface(wlan, &adapter, wlan_intf_opcode_current_connection, nullptr, &size,
                                           reinterpret_cast<PVOID *>(&link), nullptr);
    std::wstring result;
    if (error == ERROR_SUCCESS && link && link->isState == wlan_interface_state_connected) {
        const auto &association = link->wlanAssociationAttributes;
        wchar_t ssid[DOT11_SSID_MAX_LENGTH + 1]{};
        const int converted = MultiByteToWideChar(CP_UTF8, 0,
                                                  reinterpret_cast<const char *>(association.dot11Ssid.ucSSID),
                                                  static_cast<int>(association.dot11Ssid.uSSIDLength), ssid,
                                                  DOT11_SSID_MAX_LENGTH);
        if (converted > 0)
            result = std::wstring(ssid, converted) + L" · " +
                     std::to_wstring(association.wlanSignalQuality) + L" %";
    }
    if (link)
        WlanFreeMemory(link);
    WlanCloseHandle(wlan, nullptr);
    return result;
}

std::wstring summary() {
    HANDLE wlan{};
    DWORD version = 0, size = 0;
    if (WlanOpenHandle(2, nullptr, &version, &wlan) != ERROR_SUCCESS)
        return {};
    std::wstring result;
    PWLAN_INTERFACE_INFO_LIST adapters = nullptr;
    PWLAN_CONNECTION_ATTRIBUTES link = nullptr;
    if (WlanEnumInterfaces(wlan, nullptr, &adapters) == ERROR_SUCCESS && adapters->dwNumberOfItems &&
        WlanQueryInterface(wlan, &adapters->InterfaceInfo[0].InterfaceGuid, wlan_intf_opcode_current_connection,
                           nullptr, &size, reinterpret_cast<PVOID *>(&link), nullptr) == ERROR_SUCCESS &&
        link->isState == wlan_interface_state_connected) {
        const auto &a = link->wlanAssociationAttributes;
        wchar_t name[64]{};
        MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<const char *>(a.dot11Ssid.ucSSID),
                            static_cast<int>(a.dot11Ssid.uSSIDLength), name, 63);
        result = std::wstring(name) + L" · " + std::to_wstring(a.wlanSignalQuality) + L" %";
    }
    if (link)
        WlanFreeMemory(link);
    if (adapters)
        WlanFreeMemory(adapters);
    WlanCloseHandle(wlan, nullptr);
    return result;
}
} // namespace wifi_popup
