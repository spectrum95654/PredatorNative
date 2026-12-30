#include "../../../cpu_energy.hpp"

namespace cpu_energy {

GUID id(unsigned i) {
    if (i >= 20)
        return i < 22 ? cpu_power::ids[3] : i < 24 ? short_sched : long_sched;
    const auto row = i / 4;
    auto g = row < 3 ? cpu_power::ids[row] : row == 3 ? parking_min : parking_max;
    if (i % 2)
        ++g.Data4[7];
    return g;
}

bool ac(unsigned i) {
    return i < 20 ? i % 4 < 2 : i % 2 == 0;
}
} // namespace cpu_energy
