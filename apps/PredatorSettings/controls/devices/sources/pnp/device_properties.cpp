#include "../../devices_panel.hpp"

namespace devices_panel {

bool begins(const std::wstring &s, const wchar_t *p) {
    return s.rfind(p, 0) == 0;
}

std::wstring upper(std::wstring s) {
    for (auto &c : s)
        c = static_cast<wchar_t>(towupper(c));
    return s;
}

std::wstring property(HDEVINFO list, SP_DEVINFO_DATA &dev, DWORD key) {
    wchar_t b[1024]{};
    DWORD type = 0;
    return SetupDiGetDeviceRegistryPropertyW(list, &dev, key, &type, reinterpret_cast<PBYTE>(b),
                                             sizeof(b) - sizeof(wchar_t), nullptr) &&
                   type == REG_SZ
               ? std::wstring(b)
               : L"";
}

std::wstring regstr(HKEY key, const wchar_t *name) {
    wchar_t b[512]{};
    DWORD size = sizeof(b) - sizeof(wchar_t), type = 0;
    return key != INVALID_HANDLE_VALUE &&
                   RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE *>(b), &size) ==
                       ERROR_SUCCESS &&
                   type == REG_SZ
               ? std::wstring(b)
               : L"";
}

bool com_name(const std::wstring &name) {
    if (name.size() < 4 || !begins(upper(name), L"COM"))
        return false;
    return std::all_of(name.begin() + 3, name.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; });
}

std::wstring driver_version(HDEVINFO list, SP_DEVINFO_DATA &dev) {
    auto key = SetupDiOpenDevRegKey(list, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_QUERY_VALUE);
    if (key == INVALID_HANDLE_VALUE)
        return {};
    auto v = regstr(key, L"DriverVersion");
    RegCloseKey(key);
    return v;
}

PnpList::~PnpList() {
    if (h != INVALID_HANDLE_VALUE)
        SetupDiDestroyDeviceInfoList(h);
}
} // namespace devices_panel
