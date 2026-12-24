#include "nexus/providers/acer/profile_cycle.hpp"
#include "nexus/providers/acer/osd_protocol.hpp"
#include <cstdlib>
#include <iostream>
using namespace nexus;

void check(bool v) {
    if (!v) {
        std::cerr << "FAIL\n";
        std::exit(1);
    }
}

int main() {
    const Profile expected[] = {Profile::Balanced, Profile::Performance, Profile::Turbo,
                                Profile::Eco,      Profile::Quiet,       Profile::Balanced};
    const OsdState osds[] = {OsdState::Performance, OsdState::Turbo, OsdState::Eco, OsdState::Quiet,
                             OsdState::Balanced};
    for (unsigned i = 0; i < 5; ++i) {
        auto next = next_available_profile(expected[i], PowerSource::AC);
        check(next == expected[i + 1]);
        check(profile_osd(*next) == osds[i]);
    }
    check(!next_available_profile(static_cast<Profile>(255), PowerSource::AC));
    check(next_available_profile(Profile::Performance, PowerSource::AC) == Profile::Turbo);
    check(next_available_profile(Profile::Balanced, PowerSource::AC, profile_bit(Profile::Eco)) ==
          Profile::Eco);
    check(!next_available_profile(Profile::Balanced, PowerSource::AC, profile_bit(Profile::Balanced)));
    check(!next_available_profile(Profile::Balanced, PowerSource::AC, 0));
    check(next_available_profile(Profile::Balanced, PowerSource::Battery) == Profile::Eco);
    check(next_available_profile(Profile::Balanced, PowerSource::UsbPd) == Profile::Eco);
    const uint8_t good[] = {4, 0x85, 0xff}, bad[] = {4, 0x85, 0}, extra[] = {4, 0x85, 0xff, 0};
    check(is_profile_button_report(good, 3));
    check(!is_profile_button_report(good, 2));
    check(!is_profile_button_report(extra, 4));
    check(!is_profile_button_report(bad, 3));
    check(!is_profile_button_report(nullptr, 3));
    std::cout << "OK: production profile cycle, mask, power and HID report\n";
}
