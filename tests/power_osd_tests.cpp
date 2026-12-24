#include "nexus/providers/acer/power_protocol.hpp"
#include "nexus/providers/acer/osd_protocol.hpp"
#include <stdexcept>
#include <set>
using namespace nexus;

void verify(bool x) {
    if (!x)
        throw std::runtime_error("test failed");
}

int main() {
    auto q = ac_status_request();
    verify(q[0] == 0xa0 && q[2] == 0xa0 && q[5] == 3);
    Report r{};
    r[0] = 0xa0;
    r[2] = 0xe0;
    r[5] = 3;
    r[6] = 0xff;
    for (auto v : {0, 1, 4, 255}) {
        r[7] = static_cast<uint8_t>(v);
        verify(parse_ac_status(r) == v);
    }
    r[6] = 0;
    verify(!parse_ac_status(r));
    verify(confirmed_power_source(0, 0) == PowerSource::Battery);
    verify(confirmed_power_source(1, 1) == PowerSource::AC);
    verify(confirmed_power_source(4, 1) == PowerSource::UsbPd);
    verify(confirmed_power_source(0, 1) == PowerSource::UsbPd);
    verify(!confirmed_power_source(255, 1));
    verify(profile_osd(Profile::Eco) == OsdState::Eco);
}
