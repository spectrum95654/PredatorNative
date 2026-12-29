#include "../../system_info.hpp"

namespace system_info {

std::vector<unsigned char> logical(LOGICAL_PROCESSOR_RELATIONSHIP kind) {
    DWORD n = 0;
    GetLogicalProcessorInformationEx(kind, nullptr, &n);
    if (!n || n > 16u * 1024 * 1024)
        return {};
    std::vector<unsigned char> b(n);
    if (!GetLogicalProcessorInformationEx(
            kind, reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(b.data()), &n))
        return {};
    b.resize(n);
    return b;
}

void processor(Info &s) {
    s.cpu = reg_text(L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    std::array<unsigned, 256> efficiency{};
    unsigned highest = 0, lowest = 255;
    records(logical(RelationProcessorCore), [&](const auto &r) {
        if (r.Relationship != RelationProcessorCore)
            return;
        const auto &p = r.Processor;
        const unsigned ec = p.EfficiencyClass;
        ++efficiency[ec];
        ++s.cores;
        highest = (std::max)(highest, ec);
        lowest = (std::min)(lowest, ec);
        for (WORD i = 0; i < p.GroupCount; ++i)
            s.threads += bits(p.GroupMask[i].Mask);
    });
    if (s.cores) {
        s.topology = std::to_wstring(s.cores) + L" núcleos · " + std::to_wstring(s.threads) + L" hilos";
        if (highest > lowest) {
            s.p = efficiency[highest];
            s.e = s.cores - s.p;
            s.topology += L" · " + std::to_wstring(s.p) + L" P-Core / " + std::to_wstring(s.e) + L" E-Core";
        }
    }
    std::array<std::uint64_t, 3> cache{};
    records(logical(RelationCache), [&](const auto &r) {
        if (r.Relationship == RelationCache && r.Cache.Level >= 1 && r.Cache.Level <= 3)
            cache[r.Cache.Level - 1] += r.Cache.CacheSize;
    });
    const auto total = cache[0] + cache[1] + cache[2];
    if (total) {
        s.cache = size_text(total) + L" total";
        if (!cache[0] || !cache[1] || !cache[2])
            s.cache += L" (niveles detectados)";
    }
    int regs[4]{};
    __cpuid(regs, 0);
    if (regs[0] >= 0x16) {
        __cpuid(regs, 0x16);
        if (regs[1] > 0) {
            wchar_t b[48]{};
            swprintf_s(b, L"Máx. CPUID: %.2f GHz", double(regs[1]) / 1000.0);
            s.frequency = b;
        }
    }
    // Leaf 0x16 is often empty: show the base clock Windows records, labelled as such.
    if (s.frequency.empty()) {
        const DWORD mhz = reg_dword(L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"~MHz");
        if (mhz) {
            wchar_t b[48]{};
            swprintf_s(b, L"Base: %.2f GHz", double(mhz) / 1000.0);
            s.frequency = b;
        }
    }
}
} // namespace system_info
