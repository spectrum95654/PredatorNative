#include "../../devices_panel.hpp"
// Define the Windows device-property keys in this translation unit.
#include <initguid.h>
#include <devpkey.h>
#include <objbase.h>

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

std::wstring device_property(HDEVINFO list, SP_DEVINFO_DATA &dev, const DEVPROPKEY &key) {
    DEVPROPTYPE type{};
    DWORD bytes = 0;
    SetupDiGetDevicePropertyW(list, &dev, &key, &type, nullptr, 0, &bytes, 0);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || !bytes || bytes > 64 * 1024)
        return {};
    std::vector<BYTE> data(bytes + sizeof(wchar_t), 0);
    if (!SetupDiGetDevicePropertyW(list, &dev, &key, &type, data.data(), bytes, nullptr, 0))
        return {};
    if (type != DEVPROP_TYPE_STRING && type != DEVPROP_TYPE_STRING_LIST)
        return {};
    const auto *text = reinterpret_cast<const wchar_t *>(data.data());
    return text[0] ? std::wstring(text) : std::wstring();
}

std::wstring device_hardware_id(HDEVINFO list, SP_DEVINFO_DATA &dev) {
    const auto value = device_property(list, dev, DEVPKEY_Device_HardwareIds);
    const auto end = value.find(L'\0');
    return value.substr(0, end);
}

std::wstring device_container_id(HDEVINFO list, SP_DEVINFO_DATA &dev) {
    DEVPROPTYPE type{};
    GUID container{};
    if (!SetupDiGetDevicePropertyW(list, &dev, &DEVPKEY_Device_ContainerId, &type,
                                   reinterpret_cast<PBYTE>(&container), sizeof(container), nullptr, 0) ||
        type != DEVPROP_TYPE_GUID)
        return {};
    wchar_t text[40]{};
    return StringFromGUID2(container, text, static_cast<int>(sizeof(text) / sizeof(text[0]))) ? text : L"";
}

std::wstring device_location(HDEVINFO list, SP_DEVINFO_DATA &dev) {
    auto value = device_property(list, dev, DEVPKEY_Device_LocationInfo);
    return value.empty() ? property(list, dev, SPDRP_LOCATION_INFORMATION) : value;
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
