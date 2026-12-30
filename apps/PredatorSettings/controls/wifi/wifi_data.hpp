#pragma once
#include <windows.h>
#include <wlanapi.h>
#include <string>
#include <vector>

namespace wifi_popup {
struct Network {
    std::wstring name, profile, detail, band;
    DOT11_SSID ssid{};
    int quality = 0;
    bool connected = false, secured = false;
};

// IP y velocidades del adaptador; vacío si no hay enlace.
std::wstring link_info(const GUID &adapter);

// Redes visibles: conectada, guardadas y resto, cada grupo por señal.
void read_networks(HANDLE wlan, const GUID &adapter, std::vector<Network> &networks, std::wstring &status);
} // namespace wifi_popup
