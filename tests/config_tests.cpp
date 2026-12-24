#include "nexus/providers/acer/fans.hpp"
#include "nexus/providers/acer/config_protocol.hpp"
#include <stdexcept>
#include <iostream>
using namespace nexus;

void check(bool b) {
    if (!b)
        throw std::runtime_error("config test failed");
}

template <class F> void reject(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error("invalid input accepted");
}

int main() {
    for (unsigned a = 0; a < 5; ++a)
        for (unsigned b = 0; b < 5; ++b)
            check(fan_profile_stable(static_cast<Profile>(a), static_cast<Profile>(b)) == (a == b));
    check(!fan_profile_stable(static_cast<Profile>(255), static_cast<Profile>(255)));
    for (unsigned i = 1; i <= 3; ++i) {
        auto m = static_cast<MuxMode>(i);
        check(mux_command(m) == ((i << 8) | 2));
        check(decode_mux(i << 8) == m);
    }
    reject([] { mux_command(static_cast<MuxMode>(0)); });
    reject([] { decode_mux(1); });
    check(overdrive_command(true) == 0x0001000000000010ULL);
    check(overdrive_command(false) == 0x10);
    check(decode_overdrive(0x0001000001000000ULL));
    check(!decode_overdrive(0x01000000));
    check(!decode_overdrive(0));
    check(decode_overdrive(0x0001000000000000ULL));
    check(decode_windows_lock(0x0001000000000000ULL));
    check(!decode_windows_lock(0x0001000001000000ULL));
    check(windows_lock_command(true) == 2 && windows_lock_command(false) == 0x01000002);
    reject([] { decode_overdrive(1); });
    reject([] { decode_windows_lock(0x02000000); });
    for (unsigned n : {10, 20, 30})
        for (bool b : {false, true}) {
            auto cmd = usb_command({b, n});
            check((cmd & 255) == 4);
            auto d = decode_usb(cmd & ~255ULL);
            check(d.cutoff == (b ? n : 0) && d.enabled == b);
        }
    reject([] { usb_command({true, 40}); });
    auto r = keyboard_write(50, 30);
    check(r[0] == 0xa0 && r[3] == 0x0a && r[5] == 1 && r[6] == 2 && r[7] == 1 && r[9] == 50 && r[11] == 30);
    r[2] = 0xe0;
    auto k = decode_keyboard(r);
    check(k.state == 1 && k.brightness == 50 && k.timeout == 30);
    for (unsigned b : {0u, 10u, 25u, 50u, 75u, 100u})
        for (unsigned t : {0u, 30u}) {
            auto q = keyboard_write(b, t);
            check(q[0] == 0xa0 && q[2] == 0xa0 && q[3] == 0x0a && q[5] == 1 && q[6] == 2 && q[7] == 1 &&
                  q[9] == b && q[11] == t);
            q[2] = 0xe0;
            auto k = decode_keyboard(q);
            check(k.state == 1 && k.brightness == b && k.timeout == t);
        }
    reject([] { keyboard_write(101, 30); });
    reject([] { keyboard_write(50, 15); });
    for (unsigned p = 0; p <= 100; ++p) {
        check(fan_speed_command(ManualFan::Cpu, p) == ((p << 8) | 1));
        check(fan_speed_command(ManualFan::Gpu, p) == ((p << 8) | 4));
    }
    check(fan_manual_command(ManualFan::Both) == 0xc30009);
    check(fan_manual_expected(ManualFan::Cpu) == 0x43);
    check(fan_manual_expected(ManualFan::Gpu) == 0xc1);
    reject([] { fan_speed_command(ManualFan::Both, 0); });
    reject([] { fan_speed_command(ManualFan::Gpu, 101); });
    std::cout << "OK\n";
}
