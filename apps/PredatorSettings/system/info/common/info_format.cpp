#include "../../system_info.hpp"

namespace system_info {

std::wstring reg_text(const wchar_t *path, const wchar_t *value) {
    wchar_t b[512]{};
    DWORD n = sizeof(b);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, path, value, RRF_RT_REG_SZ, nullptr, b, &n) != ERROR_SUCCESS)
        return {};
    return b;
}

DWORD reg_dword(const wchar_t *path, const wchar_t *value) {
    DWORD n = sizeof(DWORD), v = 0;
    RegGetValueW(HKEY_LOCAL_MACHINE, path, value, RRF_RT_REG_DWORD, nullptr, &v, &n);
    return v;
}

std::wstring known(const std::wstring &s) {
    return s.empty() ? L"—" : s;
}

std::wstring size_text(std::uint64_t b) {
    wchar_t s[64]{};
    const double m = double(b) / (1024.0 * 1024.0);
    if (b >= 1024ull * 1024 * 1024)
        swprintf_s(s, L"%.2f GiB", m / 1024);
    else if (b >= 1024ull * 1024)
        swprintf_s(s, L"%.2f MiB", m);
    else
        swprintf_s(s, L"%.0f KiB", double(b) / 1024);
    return s;
}

unsigned bits(ULONG_PTR mask) {
    unsigned count = 0;
    while (mask) {
        mask &= mask - 1;
        ++count;
    }
    return count;
}
} // namespace system_info
