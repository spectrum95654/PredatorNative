#include "predator/power/profile_cycle.hpp"
#include <stdexcept>
#include <set>
#include <iostream>
using namespace predator;

void check(bool b) {
    if (!b)
        throw std::runtime_error("consolidation test");
}

int main() {
    for (unsigned i = 0; i < 5; ++i) {
        auto p = static_cast<Profile>(i);
        check(profile_available(p, PowerSource::AC));
        for (auto source : {PowerSource::Battery, PowerSource::UsbPd})
            check(profile_available(p, source) == (p == Profile::Eco || p == Profile::Quiet || p == Profile::Balanced));
        check(next_available_profile(p, PowerSource::AC) == next_ac_profile(p));
    }
    for (auto source : {PowerSource::Battery, PowerSource::UsbPd}) {
        check(next_available_profile(Profile::Eco, source) == Profile::Quiet);
        check(next_available_profile(Profile::Quiet, source) == Profile::Balanced);
        check(next_available_profile(Profile::Balanced, source) == Profile::Eco);
        check(automatic_profile(Profile::Balanced, source, 59, 60) == Profile::Eco);
        check(!automatic_profile(Profile::Balanced, source, 60, 60));
        check(!automatic_profile(Profile::Eco, source, 90, 60));
        check(automatic_profile(Profile::Turbo, source, 90, 60) == Profile::Balanced);
        check(automatic_profile(Profile::Turbo, source, 0, 60) == Profile::Eco);
        check(!automatic_profile(Profile::Balanced, source, 255, 60));
        check(!automatic_profile(Profile::Balanced, source, 0, 0));
    }
    check(next_available_profile(Profile::Performance, PowerSource::AC) == Profile::Turbo);
    check(!automatic_profile(Profile::Turbo, PowerSource::AC, 0, 60));
    check(!next_available_profile(static_cast<Profile>(255), PowerSource::AC));
    std::cout << "OK: source policy, cyclic skip, automatic Eco\n";
}
