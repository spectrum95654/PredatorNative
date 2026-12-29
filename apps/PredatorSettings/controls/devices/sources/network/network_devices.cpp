#include "../../devices_panel.hpp"
#include "controls/wifi/wifi_popup.hpp"
#include <objbase.h>

namespace devices_panel {
namespace {

std::wstring network_kind(ULONG type) {
    switch (type) {
    case IF_TYPE_ETHERNET_CSMACD: return L"Ethernet";
    case IF_TYPE_IEEE80211: return L"Wi-Fi";
    case IF_TYPE_PPP: return L"PPP";
    case IF_TYPE_TUNNEL: return L"Túnel";
    case IF_TYPE_WWANPP: case IF_TYPE_WWANPP2: return L"WWAN";
    default: return L"Adaptador de red";
    }
}

std::wstring ipv4_address(const IP_ADAPTER_ADDRESSES *adapter) {
    for (auto address = adapter->FirstUnicastAddress; address; address = address->Next) {
        if (!address->Address.lpSockaddr || address->Address.lpSockaddr->sa_family != AF_INET)
            continue;
        wchar_t text[INET_ADDRSTRLEN]{};
        const auto *value = reinterpret_cast<const sockaddr_in *>(address->Address.lpSockaddr);
        if (InetNtopW(AF_INET, &value->sin_addr, text, INET_ADDRSTRLEN))
            return text;
    }
    return {};
}

std::wstring adapter_id(const IP_ADAPTER_ADDRESSES *adapter, const std::wstring &fallback) {
    if (!adapter->AdapterName)
        return fallback;
    const int count = MultiByteToWideChar(CP_ACP, 0, adapter->AdapterName, -1, nullptr, 0);
    if (count <= 1)
        return fallback;
    std::wstring value(static_cast<size_t>(count), L'\0');
    MultiByteToWideChar(CP_ACP, 0, adapter->AdapterName, -1, value.data(), count);
    if (!value.empty() && value.back() == L'\0')
        value.pop_back();
    return value.empty() ? fallback : value;
}

std::wstring hardware_address(const IP_ADAPTER_ADDRESSES *adapter) {
    if (!adapter->PhysicalAddressLength)
        return {};
    constexpr wchar_t hex[] = L"0123456789ABCDEF";
    wchar_t text[3 * MAX_ADAPTER_ADDRESS_LENGTH]{};
    std::size_t used = 0;
    const ULONG count = (std::min)(adapter->PhysicalAddressLength,
                                   static_cast<ULONG>(MAX_ADAPTER_ADDRESS_LENGTH));
    for (ULONG i = 0; i < count && used + 3 < sizeof(text) / sizeof(text[0]); ++i) {
        if (i)
            text[used++] = L':';
        const BYTE value = adapter->PhysicalAddress[i];
        text[used++] = hex[value >> 4];
        text[used++] = hex[value & 0x0F];
    }
    text[used] = L'\0';
    return text;
}

} // namespace

void network(Category &group) {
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
    for (auto adapter = head; adapter; adapter = adapter->Next) {
        if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
            continue;
        const bool connected = adapter->OperStatus == IfOperStatusUp;
        const std::wstring name = adapter->FriendlyName ? adapter->FriendlyName : L"Adaptador de red";
        const auto address = ipv4_address(adapter);
        const auto kind = network_kind(adapter->IfType);
        std::wstring detail = kind + (connected ? L" · Conectado" : L" · Desconectado");
        if (!address.empty())
            detail += L" · IPv4 " + address;
        if (adapter->IfType == IF_TYPE_IEEE80211) {
            GUID interface_id{};
            const std::wstring adapter_name = adapter_id(adapter, L"");
            if (!adapter_name.empty() && CLSIDFromString(adapter_name.c_str(), &interface_id) == S_OK) {
                const auto wifi = wifi_popup::link_summary(interface_id);
                if (!wifi.empty())
                    detail += L" · " + wifi;
            }
        }
        if (connected && adapter->TransmitLinkSpeed != static_cast<ULONG64>(-1) &&
            adapter->TransmitLinkSpeed) {
            detail += L" · ↓ " + std::to_wstring(adapter->ReceiveLinkSpeed / 1000000) + L" ↑ " +
                      std::to_wstring(adapter->TransmitLinkSpeed / 1000000) + L" Mbps";
        }
        const auto mac = hardware_address(adapter);
        const std::wstring id = adapter_id(adapter, name);
        Item item{id, name, detail, mac, L"", L"", id};
        item.category = devices_core::Category::Network;
        item.transport = adapter->IfType == IF_TYPE_IEEE80211 ? devices_core::Transport::Wifi
                         : adapter->IfType == IF_TYPE_ETHERNET_CSMACD ? devices_core::Transport::Ethernet
                                                                      : devices_core::Transport::Virtual;
        item.state = connected ? devices_core::State::Connected : devices_core::State::Disconnected;
        item.hardware_id = mac;
        group.items.push_back(std::move(item));
    }
}
} // namespace devices_panel
