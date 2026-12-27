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

// Up to two internal drives, queried without read or write access.
void storage(Info &s) {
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
                    s.disk_kind = d->BusType == BusTypeNvme ? L"SSD" : L"Disco";
                } else
                    s.disk2 = text;
            }
        }
        CloseHandle(h);
    }
    wchar_t windows[MAX_PATH]{};
    ULARGE_INTEGER available{};
    if (GetWindowsDirectoryW(windows, MAX_PATH) >= 3) {
        windows[3] = 0;
        if (GetDiskFreeSpaceExW(windows, &available, nullptr, nullptr))
            s.free = L"Libre en " + std::wstring(windows, 2) + L" " + disk_size(available.QuadPart);
    }
}
} // namespace system_info
