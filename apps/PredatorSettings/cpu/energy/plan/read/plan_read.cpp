#include "../../../cpu_energy.hpp"

namespace cpu_energy {

GUID active() {
    GUID *p = nullptr;
    if (PowerGetActiveScheme(nullptr, &p) != ERROR_SUCCESS || !p)
        throw std::runtime_error("Active power plan");
    auto g = *p;
    LocalFree(p);
    return g;
}

GUID personality(const GUID &scheme) {
    constexpr GUID balanced = {0x381b4222, 0xf694, 0x41f0, {0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e}},
                   high = {0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c}},
                   saver = {0xa1841308, 0x3541, 0x4fab, {0xbc, 0x81, 0xf7, 0x15, 0x56, 0xf2, 0x0b, 0x4a}};
    if (cpu_power::same(scheme, balanced) || cpu_power::same(scheme, high) || cpu_power::same(scheme, saver))
        return scheme;
    GUID g{};
    DWORD bytes = sizeof(g), type = 0;
    if (PowerReadACValue(nullptr, &scheme, &NO_SUBGROUP_GUID, &GUID_POWERSCHEME_PERSONALITY, &type,
                         reinterpret_cast<UCHAR *>(&g), &bytes) != ERROR_SUCCESS ||
        bytes != sizeof(g))
        throw std::runtime_error("Power scheme personality");
    return g;
}

Values read(const GUID &scheme, bool defaults) {
    const auto default_scheme = defaults ? personality(scheme) : scheme;
    Values v = cpu_presets::reference;
    for (unsigned i = 0; i < v.size(); ++i) {
        if (cpu_presets::dynamic(i))
            continue;
        auto g = id(i);
        DWORD n = 0;
        DWORD rc =
            defaults
                ? (ac(i) ? PowerReadACDefaultIndex(nullptr, &default_scheme, &cpu_power::subgroup, &g, &n)
                         : PowerReadDCDefaultIndex(nullptr, &default_scheme, &cpu_power::subgroup, &g, &n))
                : (ac(i) ? PowerReadACValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n)
                         : PowerReadDCValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n));
        if (rc != ERROR_SUCCESS)
            throw std::runtime_error("CPU power parameter unavailable");
        v[i] = n;
    }
    if (!cpu_presets::valid(v))
        throw std::runtime_error("CPU power values invalid");
    return v;
}
} // namespace cpu_energy
