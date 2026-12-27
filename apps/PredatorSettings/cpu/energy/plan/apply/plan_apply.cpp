#include "../../../cpu_energy.hpp"

namespace cpu_energy {

void apply(const Values &desired) {
    if (!cpu_presets::valid(desired))
        throw std::invalid_argument("CPU power bounds");
    auto scheme = active();
    auto before = read(scheme, false);
    auto order = cpu_power_model::order(before, desired);
    std::array<unsigned, 26> changed{};
    unsigned count = 0;
    auto put = [&](unsigned i, unsigned n) {
        auto g = id(i);
        return (ac(i)
                    ? PowerWriteACValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, n)
                    : PowerWriteDCValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, n)) == ERROR_SUCCESS;
    };
    try {
        for (auto i : order)
            if (!cpu_presets::dynamic(i) && desired[i] != before[i]) {
                if (!put(i, desired[i]))
                    throw std::runtime_error("CPU power write");
                changed[count++] = i;
            }
        if (!cpu_power::same(active(), scheme))
            throw std::runtime_error("Power plan changed");
        if (count != 0 && PowerSetActiveScheme(nullptr, &scheme) != ERROR_SUCCESS)
            throw std::runtime_error("Power plan activation");
        if (!cpu_presets::matches(read(scheme, false), desired))
            throw std::runtime_error("CPU power confirmation");
    } catch (...) {
        while (count) {
            auto i = changed[--count];
            put(i, before[i]);
        }
        try {
            if (cpu_power::same(active(), scheme))
                PowerSetActiveScheme(nullptr, &scheme);
        } catch (...) {}
        throw;
    }
}
} // namespace cpu_energy
