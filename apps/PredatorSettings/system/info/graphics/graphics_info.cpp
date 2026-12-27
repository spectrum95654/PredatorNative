#include "../../system_info.hpp"

namespace system_info {

std::wstring device_name(HDEVINFO h, SP_DEVINFO_DATA &d, DWORD key) {
    wchar_t b[512]{};
    DWORD t = 0;
    if (SetupDiGetDeviceRegistryPropertyW(h, &d, key, &t, reinterpret_cast<PBYTE>(b),
                                          sizeof(b) - sizeof(wchar_t), nullptr) &&
        t == REG_SZ)
        return b;
    return {};
}

void graphics(Info &s) {
    static constexpr GUID display_class{
        0x4d36e968, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18}};
    struct List {
        HDEVINFO h;
        ~List() {
            if (h != INVALID_HANDLE_VALUE)
                SetupDiDestroyDeviceInfoList(h);
        }
    } list{SetupDiGetClassDevsW(&display_class, nullptr, nullptr, DIGCF_PRESENT)};
    if (list.h == INVALID_HANDLE_VALUE)
        return;
    for (DWORD i = 0;; ++i) {
        SP_DEVINFO_DATA d{sizeof(d)};
        if (!SetupDiEnumDeviceInfo(list.h, i, &d))
            break;
        auto name = device_name(list.h, d, SPDRP_FRIENDLYNAME);
        if (name.empty())
            name = device_name(list.h, d, SPDRP_DEVICEDESC);
        if (name.empty() || name == s.gpu1)
            continue;
        std::wstring detail;
        auto key = SetupDiOpenDevRegKey(list.h, &d, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_QUERY_VALUE);
        if (key != INVALID_HANDLE_VALUE) {
            ULONGLONG v = 0;
            DWORD n = sizeof(v), t = 0;
            if (RegQueryValueExW(key, L"HardwareInformation.qwMemorySize", nullptr, &t,
                                 reinterpret_cast<BYTE *>(&v), &n) == ERROR_SUCCESS &&
                t == REG_QWORD && v && v < 128ull * 1024 * 1024 * 1024)
                detail = L"VRAM " + size_text(v);
            wchar_t driver[64]{};
            n = sizeof(driver) - sizeof(wchar_t);
            if (RegQueryValueExW(key, L"DriverVersion", nullptr, &t, reinterpret_cast<BYTE *>(driver), &n) ==
                    ERROR_SUCCESS &&
                t == REG_SZ)
                detail += (detail.empty() ? L"" : L" · ") + std::wstring(L"Controlador ") + driver;
            RegCloseKey(key);
        }
        if (s.gpu1.empty()) {
            s.gpu1 = name;
            s.gpu1_detail = detail;
        } else if (s.gpu2.empty()) {
            s.gpu2 = name;
            s.gpu2_detail = detail;
        }
    }
}
} // namespace system_info
