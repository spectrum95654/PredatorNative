#include "../../devices_panel.hpp"

namespace devices_panel {

void bluetooth(Category &group) {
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

void displays(Category &group) {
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

void storage(Category &group) {
    DWORD mask = GetLogicalDrives();
    for (unsigned i = 0; i < 26; ++i)
        if (mask & (1u << i)) {
            wchar_t root[] = {static_cast<wchar_t>(L'A' + i), L':', L'\\', 0};
            auto type = GetDriveTypeW(root);
            if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE && type != DRIVE_CDROM)
                continue;
            std::wstring name = root, detail = type == DRIVE_REMOVABLE ? L"Extraíble"
                                               : type == DRIVE_CDROM   ? L"Óptica"
                                                                       : L"Unidad fija";
            wchar_t label[64]{};
            ULARGE_INTEGER free{};
            if (type != DRIVE_CDROM) {
                if (GetVolumeInformationW(root, label, 64, nullptr, nullptr, nullptr, nullptr, 0) && label[0])
                    name += std::wstring(L" ") + label;
                if (GetDiskFreeSpaceExW(root, &free, nullptr, nullptr))
                    detail = std::to_wstring(free.QuadPart / 1073741824ull) + L" GB libres";
            }
            group.items.push_back({root, name, detail});
        }
}
} // namespace devices_panel
