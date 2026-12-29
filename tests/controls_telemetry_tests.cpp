#include "controls/performance/collector/gpu/gpu_model.hpp"
#include "predator/input/touchpad.hpp"
#include "../apps/common/ipc_names.hpp"
#include <iostream>
#include <limits>
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            std::cerr << "failed: " << #x << '\n';                                                           \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)

int main() {
    using namespace gpu_telemetry;
    CHECK(predator_ipc::unique_messages());
    CHECK(predator_ipc::hotkeys_state_message == 0x8000 + 211);
    CHECK(predator_ipc::hotkeys_profile_message == 0x8000 + 212);
    CHECK(predator_ipc::hotkeys_profile_error_message == 0x8000 + 213);
    auto key = parse_engine(L"pid_2032_luid_0x00000000_0x0000ABCD_phys_0_eng_3_engtype_3D");
    CHECK(key && key->low == 0xabcd && key->high == 0 && key->phys == 0 && key->engine == 3);
    CHECK(!parse_engine(L"invalid"));
    CHECK(!parse_engine(L"pid_0_luid_0x00000000_0x0000abcd_phys_4294967296_eng_3_engtype_3D"));
    auto m = parse_memory(L"luid_0x00000000_0x0000ABCD_phys_0");
    CHECK(m && m->low == 0xabcd && m->phys == 0);
    CHECK(!parse_memory(L"luid_0x0_0x1_phys_0_extra"));
    std::vector<std::pair<EngineKey, double>> rows{
        {*key, 20}, {*key, 35}, {{0, 0xabcd, 0, 4}, 45}, {{0, 0xabcd, 1, 3}, 15}, {{0, 0xff, 0, 3}, 100}};
    CHECK(busiest(rows, 0, 0xabcd) == 55);
    CHECK(busiest(rows, 0, 0xff) == 100);
    CHECK(!busiest(rows, 0, 0x1234));
    rows.push_back({*key, 70});
    CHECK(busiest(rows, 0, 0xabcd) == 100);
    rows.push_back({*key, std::numeric_limits<double>::quiet_NaN()});
    CHECK(!busiest(rows, 0, 0xabcd));
    CHECK(memory_percent(1, 4) == 25);
    CHECK(memory_percent(5, 4) == 100);
    CHECK(!memory_percent(1, 0));
    CHECK(temperature_tenths(425, true) == 43);
    CHECK(!temperature_tenths(425, false));
    CHECK(!temperature_tenths(0, true));
    CHECK(!temperature_tenths(1500, true));
    using predator::TouchpadClick;
    CHECK(predator::touchpad_click(std::nullopt, false) == TouchpadClick::Unavailable);
    CHECK(predator::touchpad_click(predator::TouchpadSnapshot{false, false}, false) == TouchpadClick::Enable);
    CHECK(predator::touchpad_click(predator::TouchpadSnapshot{true, false}, false) == TouchpadClick::NeedsMouse);
    CHECK(predator::touchpad_click(predator::TouchpadSnapshot{true, true}, false) == TouchpadClick::Disable);
    CHECK(predator::touchpad_click(predator::TouchpadSnapshot{true, true}, true) == TouchpadClick::PhysicalBlock);
    CHECK(predator::effective_touchpad(false, true) == false);
    CHECK(predator::effective_touchpad(true, false) == false);
    CHECK(predator::effective_touchpad(true, true) == true);
    CHECK(predator::effective_touchpad(std::nullopt, true) == true);
    CHECK(!predator::effective_touchpad(std::nullopt, std::nullopt));
    std::cout << "controls telemetry OK\n";
}
