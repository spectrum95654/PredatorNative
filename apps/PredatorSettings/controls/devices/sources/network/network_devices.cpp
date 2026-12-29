#include "../../devices_panel.hpp"

namespace devices_panel {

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
        std::wstring detail = ip == L"—" ? L"Conectado" : ip;
        if (a->IfType == IF_TYPE_ETHERNET_CSMACD && a->TransmitLinkSpeed != static_cast<ULONG64>(-1))
            detail += L" · ↓ " + std::to_wstring(a->ReceiveLinkSpeed / 1000000) + L" ↑ " +
                      std::to_wstring(a->TransmitLinkSpeed / 1000000) + L" Mbps";
        group.items.push_back({name, name, detail});
    }
}
} // namespace devices_panel
