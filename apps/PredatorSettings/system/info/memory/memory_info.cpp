#include "../../system_info.hpp"

namespace system_info {

// SMBIOS type 17: installed module technology and configured transfer rate.
// Never use unbounded strings or trust a record length beyond the firmware buffer.
unsigned word(const unsigned char *p) {
    return unsigned(p[0]) | (unsigned(p[1]) << 8);
}

// SMBIOS string number `index` (1-based) of the structure whose strings start at `pos`.
std::wstring smbios_text(const std::vector<unsigned char> &b, size_t pos, size_t end, unsigned index) {
    for (unsigned i = 1; index && pos < end && b[pos]; ++i) {
        std::wstring text;
        while (pos < end && b[pos])
            text += static_cast<wchar_t>(b[pos++]);
        if (i == index)
            return text;
        ++pos;
    }
    return {};
}

void memory(Info &s) {
    ULONGLONG kb = 0;
    if (GetPhysicallyInstalledSystemMemory(&kb) && kb)
        s.ram = size_text(kb * 1024ull);
    constexpr DWORD provider = 0x52534D42u;
    DWORD n = GetSystemFirmwareTable(provider, 0, nullptr, 0);
    if (n < 8 || n > 16u * 1024 * 1024)
        return;
    std::vector<unsigned char> b(n);
    if (GetSystemFirmwareTable(provider, 0, b.data(), n) != n)
        return;
    DWORD length = 0;
    std::memcpy(&length, b.data() + 4, 4);
    const size_t end = (std::min)(b.size(), size_t(length) + 8);
    unsigned type = 0, rate = 0, slots = 0, used = 0;
    std::wstring sizes;
    bool mixed = false;
    for (size_t pos = 8; pos + 4 <= end;) {
        auto *p = b.data() + pos;
        const size_t len = p[1];
        if (len < 4 || len > end - pos)
            break;
        size_t next = pos + len;
        while (next + 1 < end && (b[next] || b[next + 1]))
            ++next;
        if (next + 1 >= end)
            break;
        if (p[0] == 1 && len >= 8)
            s.serial = smbios_text(b, pos + len, end, p[7]);
        if (p[0] == 17 && len >= 0x15) {
            ++slots;
            const unsigned raw = word(p + 0x0c);
            if (raw && raw != 0xffff) {
                std::uint64_t mib = (raw & 0x8000) ? (raw & 0x7fff) / 1024 : raw;
                if (raw == 0x7fff && len >= 0x20)
                    mib = (word(p + 0x1c) | (std::uint64_t(word(p + 0x1e)) << 16)) & 0x7fffffffu;
                if (++used <= 4)
                    sizes += (sizes.empty() ? L"" : L" + ") + std::to_wstring(mib / 1024);
            }
        }
        if (p[0] == 17 && len >= 0x15 && word(p + 0x0c) != 0) {
            unsigned t = p[0x12];
            if (type && type != t)
                mixed = true;
            else
                type = t;
            unsigned speed = len >= 0x22 ? word(p + 0x20) : 0;
            if (speed && speed != 0xffff)
                rate = rate ? (std::min)(rate, speed) : speed;
        }
        if (p[0] == 127)
            break;
        pos = next + 2;
    }
    if (used)
        s.slots = std::to_wstring(used) + L" de " + std::to_wstring(slots) + L" ranuras: " + sizes + L" GiB";
    const wchar_t *tech = type == 0x1a   ? L"DDR4"
                          : type == 0x22 ? L"DDR5"
                          : type == 0x18 ? L"DDR3"
                          : type == 0x23 ? L"LPDDR5"
                          : type == 0x1e ? L"LPDDR4"
                                         : nullptr;
    if (!mixed && tech) {
        if (!s.ram.empty())
            s.ram += L" · ";
        s.ram += tech;
    }
    if (rate) {
        if (!s.ram.empty())
            s.ram += L" · ";
        s.ram += std::to_wstring(rate) + L" MT/s";
    }
}
} // namespace system_info
