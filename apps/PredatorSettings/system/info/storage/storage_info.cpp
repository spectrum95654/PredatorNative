#include "../../system_info.hpp"

namespace system_info {

std::wstring disk_size(std::uint64_t bytes) {
    wchar_t s[32]{};
    if (bytes >= 1000000000000ull)
        swprintf_s(s, L"%.2f TB", double(bytes) / 1e12);
    else
        swprintf_s(s, L"%.0f GB", double(bytes) / 1e9);
    return s;
}

struct FreeSpace {
    std::uint64_t total = 0;
    unsigned volumes = 0;
    wchar_t letter = 0;
    std::wstring detail;
};

// Free space of every lettered volume stored on one physical drive.
static FreeSpace free_space(unsigned disk) {
    FreeSpace result;
    const DWORD drives = GetLogicalDrives();
    for (wchar_t letter = L'A'; letter <= L'Z'; ++letter) {
        const wchar_t root[] = {letter, L':', L'\\', 0};
        if (!(drives & (1u << (letter - L'A'))) || GetDriveTypeW(root) != DRIVE_FIXED)
            continue;
        const wchar_t path[] = {L'\\', L'\\', L'.', L'\\', letter, L':', 0};
        const HANDLE h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        // Volumes spanning several drives do not fit in one extent and are skipped.
        VOLUME_DISK_EXTENTS extents{};
        DWORD n = 0;
        ULARGE_INTEGER available{};
        if (DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0, &extents, sizeof(extents), &n,
                            nullptr) &&
            extents.NumberOfDiskExtents == 1 && extents.Extents[0].DiskNumber == disk &&
            GetDiskFreeSpaceExW(root, &available, nullptr, nullptr)) {
            result.total += available.QuadPart;
            ++result.volumes;
            result.letter = letter;
            std::wstring size = disk_size(available.QuadPart);
            if (size.size() > 3 && size.compare(size.size() - 3, 3, L" GB") == 0)
                size.resize(size.size() - 3);
            result.detail += (result.detail.empty() ? L"" : L" · ") + std::wstring(1, letter) + L": " + size;
        }
        CloseHandle(h);
    }
    return result;
}

// Up to two internal drives, queried without read or write access.
void storage(Info &s) {
    FreeSpace space[2];
    for (unsigned i = 0; i < 8 && s.disk2.empty(); ++i) {
        const auto path = L"\\\\.\\PhysicalDrive" + std::to_wstring(i);
        const HANDLE h = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                     OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        STORAGE_PROPERTY_QUERY query{};
        query.PropertyId = StorageDeviceProperty;
        query.QueryType = PropertyStandardQuery;
        alignas(8) unsigned char b[1024]{}, g[256]{};
        DWORD n = 0, gn = 0;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), b, sizeof(b) - 1, &n,
                            nullptr) &&
            n >= sizeof(STORAGE_DEVICE_DESCRIPTOR)) {
            const auto *d = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR *>(b);
            if (!d->RemovableMedia && d->BusType != BusTypeUsb && d->ProductIdOffset && d->ProductIdOffset < n) {
                std::wstring text;
                for (size_t c = d->ProductIdOffset; c < n && b[c]; ++c)
                    text += static_cast<wchar_t>(b[c]);
                while (!text.empty() && text.back() == L' ')
                    text.pop_back();
                if (DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0, g, sizeof(g), &gn, nullptr))
                    text += L" · " + disk_size(static_cast<std::uint64_t>(
                                        reinterpret_cast<const DISK_GEOMETRY_EX *>(g)->DiskSize.QuadPart));
                if (s.disk1.empty()) {
                    s.disk1 = text;
                    space[0] = free_space(i);
                    s.disk_kind = d->BusType == BusTypeNvme ? L"SSD" : L"Disco";
                } else {
                    s.disk2 = text;
                    space[1] = free_space(i);
                }
            }
        }
        CloseHandle(h);
    }
    if (!s.disk2.empty()) {
        for (unsigned d = 0; d < 2; ++d)
            if (space[d].volumes)
                s.free += (s.free.empty() ? L"Libre: " : L" · ") + std::wstring(L"disco ") +
                          std::to_wstring(d + 1) + L" " + disk_size(space[d].total);
    } else if (space[0].volumes == 1) {
        s.free = L"Libre en " + std::wstring(1, space[0].letter) + L": " + disk_size(space[0].total);
    } else if (space[0].volumes) {
        s.free = L"Libre: " + disk_size(space[0].total) + L" (" + space[0].detail + L")";
    }
    if (!s.free.empty())
        return;
    // Drives that Windows cannot map to volumes: show the system volume.
    wchar_t windows[MAX_PATH]{};
    ULARGE_INTEGER available{};
    if (GetWindowsDirectoryW(windows, MAX_PATH) >= 3) {
        windows[3] = 0;
        if (GetDiskFreeSpaceExW(windows, &available, nullptr, nullptr))
            s.free = L"Libre en " + std::wstring(windows, 2) + L" " + disk_size(available.QuadPart);
    }
}
} // namespace system_info
