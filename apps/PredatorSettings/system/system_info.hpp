#pragma once
// Read-only inventory; queried only when the System page is first opened.
#include <windows.h>
#include <setupapi.h>
#include <winioctl.h>
#include <intrin.h>
#include <array>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cwchar>

namespace system_info {
std::wstring reg_text(const wchar_t *path, const wchar_t *value);

DWORD reg_dword(const wchar_t *path, const wchar_t *value);

std::wstring known(const std::wstring &s);

std::wstring size_text(std::uint64_t b);

struct Info {
    std::wstring model, cpu, topology, cache, frequency, ram, display, bios, board, windows, gpu1, gpu2;
    std::wstring slots, serial, bios_date, gpu1_detail, gpu2_detail, panel, hdr, disk1, disk2, disk_kind, free;
    std::vector<std::wstring> ram_modules; // Maker and part number, one per installed module.
    unsigned p = 0, e = 0, cores = 0, threads = 0;
};

unsigned bits(ULONG_PTR mask);

std::vector<unsigned char> logical(LOGICAL_PROCESSOR_RELATIONSHIP kind);

template <class F> inline void records(const std::vector<unsigned char> &b, F f) {
    for (size_t pos = 0; pos + 8 <= b.size();) {
        auto *r = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(b.data() + pos);
        if (r->Size < 8 || r->Size > b.size() - pos)
            break;
        f(*r);
        pos += r->Size;
    }
}

void processor(Info &s);

// SMBIOS type 17: installed module technology and configured transfer rate.
// Never use unbounded strings or trust a record length beyond the firmware buffer.
unsigned word(const unsigned char *p);

// SMBIOS string number `index` (1-based) of the structure whose strings start at `pos`.
std::wstring smbios_text(const std::vector<unsigned char> &b, size_t pos, size_t end, unsigned index);

void memory(Info &s);

std::wstring device_name(HDEVINFO h, SP_DEVINFO_DATA &d, DWORD key);

void graphics(Info &s);

std::wstring disk_size(std::uint64_t bytes);

// Up to two internal drives, queried without read or write access.
void storage(Info &s);

// Panel name and HDR of the internal screen (first active one otherwise).
// Returns its GDI device name so the resolution describes the same screen.
std::wstring screen(Info &s);

Info read();
}
