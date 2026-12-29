#include "../../devices_panel.hpp"
#include <winioctl.h>
#include <cmath>

namespace devices_panel {
namespace {

std::wstring bus_name(STORAGE_BUS_TYPE bus) {
    switch (bus) {
    case BusTypeNvme: return L"NVMe";
    case BusTypeSata: return L"SATA";
    case BusTypeAta: return L"ATA";
    case BusTypeUsb: return L"USB";
    case BusTypeScsi: return L"SCSI";
    case BusTypeRAID: return L"RAID";
    case BusType1394: return L"IEEE 1394";
    case BusTypeSd: return L"SD";
    case BusTypeMmc: return L"MMC";
    default: return L"Almacenamiento";
    }
}

std::wstring descriptor_text(const std::vector<BYTE> &buffer, DWORD offset) {
    if (!offset || offset >= buffer.size())
        return {};
    const char *value = reinterpret_cast<const char *>(buffer.data() + offset);
    const size_t available = buffer.size() - offset;
    size_t length = 0;
    while (length < available && value[length])
        ++length;
    if (!length)
        return {};
    const int required = MultiByteToWideChar(CP_ACP, 0, value, static_cast<int>(length), nullptr, 0);
    if (required <= 0)
        return {};
    std::wstring result(static_cast<size_t>(required), L'\0');
    MultiByteToWideChar(CP_ACP, 0, value, static_cast<int>(length), result.data(), required);
    while (!result.empty() && (result.back() == L' ' || result.back() == L'\t'))
        result.pop_back();
    return result;
}

std::wstring disk_capacity(HANDLE drive) {
    std::vector<BYTE> bytes(sizeof(DISK_GEOMETRY_EX) + 1024);
    DWORD returned = 0;
    if (!DeviceIoControl(drive, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0, bytes.data(),
                         static_cast<DWORD>(bytes.size()), &returned, nullptr) ||
        returned < sizeof(DISK_GEOMETRY_EX))
        return {};
    const auto *geometry = reinterpret_cast<const DISK_GEOMETRY_EX *>(bytes.data());
    const auto size = static_cast<std::uint64_t>(geometry->DiskSize.QuadPart);
    if (!size)
        return {};
    wchar_t value[48]{};
    if (size >= 1000000000000ull)
        swprintf_s(value, L"%.2f TB", static_cast<double>(size) / 1e12);
    else
        swprintf_s(value, L"%.0f GB", static_cast<double>(size) / 1e9);
    return value;
}

std::wstring volume_capacity(std::uint64_t bytes) {
    wchar_t value[48]{};
    if (bytes >= 1000000000000ull)
        swprintf_s(value, L"%.2f TB", static_cast<double>(bytes) / 1e12);
    else
        swprintf_s(value, L"%.0f GB", static_cast<double>(bytes) / 1e9);
    return value;
}

void add_display_fallback(Category &group) {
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
            Item item{mon.DeviceID, mon.DeviceString, detail, L"", L"", L"", mon.DeviceID};
            item.category = devices_core::Category::Display;
            item.transport = devices_core::Transport::Display;
            item.state = devices_core::State::Connected;
            group.items.push_back(std::move(item));
        }
    }
}

} // namespace

void bluetooth(Category &group) {
    BLUETOOTH_DEVICE_SEARCH_PARAMS search{sizeof(search)};
    search.fReturnConnected = TRUE;
    search.fReturnAuthenticated = TRUE;
    search.fReturnRemembered = TRUE;
    search.fReturnUnknown = FALSE;
    search.fIssueInquiry = FALSE;
    BLUETOOTH_DEVICE_INFO info{sizeof(info)};
    auto h = BluetoothFindFirstDevice(&search, &info);
    if (!h)
        return;
    do {
        wchar_t id[40]{};
        swprintf_s(id, L"%012llX", static_cast<unsigned long long>(info.Address.ullLong));
        const bool connected = info.fConnected != FALSE;
        Item item{id,
                  info.szName[0] ? info.szName : L"Bluetooth",
                  connected ? L"Conectado" : L"Emparejado · desconectado",
                  L"",
                  L"",
                  L"",
                  id};
        item.category = devices_core::Category::Bluetooth;
        item.transport = devices_core::Transport::Bluetooth;
        item.state = connected ? devices_core::State::Connected : devices_core::State::Paired;
        group.items.push_back(std::move(item));
        info.dwSize = sizeof(info);
    } while (BluetoothFindNextDevice(h, &info));
    BluetoothFindDeviceClose(h);
}

void displays(Category &group) {
    UINT32 path_count = 0, mode_count = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &path_count, &mode_count) != ERROR_SUCCESS ||
        !path_count || path_count > 64 || mode_count > 128) {
        add_display_fallback(group);
        return;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(path_count);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(mode_count);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &path_count, paths.data(), &mode_count, modes.data(), nullptr) !=
        ERROR_SUCCESS) {
        add_display_fallback(group);
        return;
    }
    paths.resize(path_count);
    modes.resize(mode_count);
    for (const auto &path : paths) {
        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target), path.targetInfo.adapterId,
                         path.targetInfo.id};
        DisplayConfigGetDeviceInfo(&target.header);
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source), path.sourceInfo.adapterId,
                         path.sourceInfo.id};
        DisplayConfigGetDeviceInfo(&source.header);

        std::wstring detail;
        const auto source_index = path.sourceInfo.modeInfoIdx;
        if (source_index != DISPLAYCONFIG_PATH_MODE_IDX_INVALID && source_index < modes.size() &&
            modes[source_index].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
            const auto &mode = modes[source_index].sourceMode;
            detail = std::to_wstring(mode.width) + L" × " + std::to_wstring(mode.height);
        }
        const auto refresh = path.targetInfo.refreshRate;
        if (refresh.Denominator && refresh.Numerator) {
            const auto hz = static_cast<unsigned>((refresh.Numerator + refresh.Denominator / 2) / refresh.Denominator);
            detail += (detail.empty() ? L"" : L" · ") + std::to_wstring(hz) + L" Hz";
        }
        std::wstring id;
        if (target.monitorDevicePath[0])
            id = target.monitorDevicePath;
        else if (source.viewGdiDeviceName[0])
            id = source.viewGdiDeviceName;
        else
            id = std::to_wstring(path.targetInfo.id);
        const std::wstring name = target.monitorFriendlyDeviceName[0]
                                      ? std::wstring(target.monitorFriendlyDeviceName)
                                      : std::wstring(L"Pantalla");
        Item item{id, name, detail, L"", L"", L"", id};
        item.category = devices_core::Category::Display;
        item.transport = devices_core::Transport::Display;
        item.state = devices_core::State::Connected;
        group.items.push_back(std::move(item));
    }
    if (group.items.empty())
        add_display_fallback(group);
}

void storage(Category &group) {
    // Physical disks: model, bus and capacity are queried without write access.
    for (unsigned index = 0; index < 32; ++index) {
        const std::wstring path = L"\\\\.\\PhysicalDrive" + std::to_wstring(index);
        const HANDLE drive = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (drive == INVALID_HANDLE_VALUE)
            continue;

        STORAGE_PROPERTY_QUERY query{};
        query.PropertyId = StorageDeviceProperty;
        query.QueryType = PropertyStandardQuery;
        std::vector<BYTE> data(4096);
        DWORD returned = 0;
        if (DeviceIoControl(drive, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), data.data(),
                            static_cast<DWORD>(data.size()), &returned, nullptr) &&
            returned >= sizeof(STORAGE_DEVICE_DESCRIPTOR)) {
            const auto *descriptor = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR *>(data.data());
            const auto bus = descriptor->BusType;
            std::wstring manufacturer = descriptor_text(data, descriptor->VendorIdOffset);
            std::wstring model = descriptor_text(data, descriptor->ProductIdOffset);
            if (model.empty())
                model = L"Disco físico " + std::to_wstring(index);
            if (!manufacturer.empty() && model.find(manufacturer) == std::wstring::npos)
                model = manufacturer + L" " + model;
            const auto capacity = disk_capacity(drive);
            const auto bus_label = bus_name(bus);
            std::wstring detail = bus_label;
            if (!capacity.empty())
                detail += L" · " + capacity;
            Item item{L"PHYSICALDRIVE" + std::to_wstring(index), model, detail, L"", manufacturer, L"",
                      L"PHYSICALDRIVE" + std::to_wstring(index)};
            item.category = devices_core::Category::Storage;
            item.transport = bus == BusTypeNvme ? devices_core::Transport::Nvme
                             : bus == BusTypeSata || bus == BusTypeAta ? devices_core::Transport::Sata
                             : bus == BusTypeUsb ? devices_core::Transport::UsbStorage
                             : bus == BusTypeScsi || bus == BusTypeRAID ? devices_core::Transport::Scsi
                                                                       : devices_core::Transport::Unknown;
            item.state = devices_core::State::Available;
            group.items.push_back(std::move(item));
        }
        CloseHandle(drive);
    }

    // Logical volumes are separate records; this avoids pretending a drive
    // letter is the physical disk itself.
    const DWORD drives = GetLogicalDrives();
    for (unsigned index = 0; index < 26; ++index) {
        if (!(drives & (1u << index)))
            continue;
        wchar_t root[] = {static_cast<wchar_t>(L'A' + index), L':', L'\\', 0};
        const UINT type = GetDriveTypeW(root);
        if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE && type != DRIVE_CDROM)
            continue;
        wchar_t volume_name[MAX_PATH]{};
        GetVolumeNameForVolumeMountPointW(root, volume_name, MAX_PATH);
        wchar_t label[128]{};
        GetVolumeInformationW(root, label, static_cast<DWORD>(sizeof(label) / sizeof(label[0])), nullptr, nullptr, nullptr, nullptr, 0);
        const std::wstring letter = std::wstring(1, root[0]) + L":";
        std::wstring title = letter;
        if (label[0])
            title += L" · " + std::wstring(label);
        std::wstring detail = type == DRIVE_REMOVABLE ? L"Volumen extraíble"
                              : type == DRIVE_CDROM ? L"Unidad óptica"
                                                    : L"Volumen local";
        if (type != DRIVE_CDROM) {
            ULARGE_INTEGER available{}, total{};
            if (GetDiskFreeSpaceExW(root, &available, &total, nullptr))
                detail += L" · " + volume_capacity(available.QuadPart) + L" libres / " +
                          volume_capacity(total.QuadPart);
        }
        const std::wstring id = volume_name[0] ? std::wstring(volume_name) : letter;
        Item item{id, title, detail, letter, L"", L"", id};
        item.category = devices_core::Category::Storage;
        item.transport = type == DRIVE_REMOVABLE ? devices_core::Transport::UsbStorage
                                                  : devices_core::Transport::Unknown;
        item.state = devices_core::State::Available;
        group.items.push_back(std::move(item));
    }
}

} // namespace devices_panel
