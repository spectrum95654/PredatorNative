#include "../../devices_panel.hpp"

namespace devices_panel {

std::wstring rate_text(ULONG64 speed) {
    if (!speed || speed == ~ULONG64(0))
        return L"—";
    wchar_t b[48]{};
    if (speed >= 1000000000ull)
        swprintf_s(b, L"%.2f Gbps", double(speed) / 1e9);
    else
        swprintf_s(b, L"%.1f Mbps", double(speed) / 1e6);
    return b;
}

void network(Category &group, std::wstring &net_name, std::wstring &net_ip, std::wstring &net_rx,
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
} // namespace devices_panel
