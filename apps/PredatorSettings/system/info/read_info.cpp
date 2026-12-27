#include "../system_info.hpp"

namespace system_info {

Info read() {
    Info s;
    constexpr auto bios = L"HARDWARE\\DESCRIPTION\\System\\BIOS",
                   win = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    s.model = reg_text(bios, L"SystemProductName");
    auto manufacturer = reg_text(bios, L"SystemManufacturer");
    if (!manufacturer.empty() && s.model.find(manufacturer) == std::wstring::npos)
        s.model = manufacturer + L" · " + s.model;
    s.bios = reg_text(bios, L"BIOSVersion");
    s.board = reg_text(bios, L"BaseBoardProduct");
    auto build = reg_text(win, L"CurrentBuildNumber"), version = reg_text(win, L"DisplayVersion");
    s.windows = L"Windows x64";
    if (!version.empty())
        s.windows += L" · " + version;
    if (!build.empty())
        s.windows += L" · " + build + L"." + std::to_wstring(reg_dword(win, L"UBR"));
    const auto date = reg_text(bios, L"BIOSReleaseDate"); // MM/DD/YYYY
    s.bios_date = date.size() == 10 ? date.substr(3, 3) + date.substr(0, 3) + date.substr(6) : date;
    processor(s);
    memory(s);
    graphics(s);
    storage(s);
    const auto device = screen(s);
    const wchar_t *monitor = device.empty() ? nullptr : device.c_str();
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(monitor, ENUM_CURRENT_SETTINGS, &dm)) {
        unsigned maxhz = dm.dmDisplayFrequency;
        for (DWORD i = 0;; ++i) {
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            if (!EnumDisplaySettingsW(monitor, i, &mode))
                break;
            if (mode.dmPelsWidth == dm.dmPelsWidth && mode.dmPelsHeight == dm.dmPelsHeight &&
                mode.dmBitsPerPel == dm.dmBitsPerPel)
                maxhz = (std::max)(maxhz, static_cast<unsigned>(mode.dmDisplayFrequency));
        }
        s.display = std::to_wstring(dm.dmPelsWidth) + L" × " + std::to_wstring(dm.dmPelsHeight) + L" · " +
                    std::to_wstring(maxhz) + L" Hz máx.";
    }
    return s;
}
} // namespace system_info
