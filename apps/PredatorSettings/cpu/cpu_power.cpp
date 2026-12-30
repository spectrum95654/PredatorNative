#include "cpu_power.hpp"

namespace cpu_power {

bool same(const GUID &a, const GUID &b) {
    return InlineIsEqualGUID(a, b) != FALSE;
}
}
