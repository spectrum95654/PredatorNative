#include "nexus/providers/acer/lighting_protocol.hpp"
#include <stdexcept>
#include <cstdlib>
using namespace nexus;

void check(bool ok) {
    if (!ok)
        std::exit(1);
}

int main() {
    for (unsigned m = 1; m <= 7; ++m) {
        check(led_target_available(m, LedTarget::Keyboard) == bool(m & 1));
        check(led_target_available(m, LedTarget::Button) == bool(m & 2));
        check(led_target_available(m, LedTarget::Lid) == bool(m & 4));
    }
    for (unsigned m : {0u, 8u, 255u})
        try {
            led_target_available(m, LedTarget::Keyboard);
            return 1;
        } catch (const std::invalid_argument &) {}
    try {
        led_target_available(7, static_cast<LedTarget>(0xff));
        return 1;
    } catch (const std::invalid_argument &) {}
    check(led_target_mask({0xa1, 1, 0x21}) == 1);
    check(led_target_mask({0xa1, 2, 0x83, 0x65}) == 6);
    try {
        led_target_mask({0xa1, 1, 0xff});
        return 1;
    } catch (const std::runtime_error &) {}
    try {
        led_target_mask({0xa1, 0});
        return 1;
    } catch (const std::runtime_error &) {}
    check(led_target_mask({0xa1, 3, 0x65, 0x21, 0x83}) == 7);
    auto c = parse_led_caps({0xa3, 0x21, 1, 9, 4, 0xfb, 7}, LedTarget::Keyboard);
    check(c.zones == 4 && c.modes == 0x7fb);
    for (unsigned m : {1u, 2u, 4u, 8u, 15u})
        check(led_effect({LedTarget::Keyboard, m, LedEffect::Direct, 50, 0, 0, {255, 0, 0}}) ==
              LedReport{0xa4, 0x21, 2, 50, 0, 0, 255, 0, 0, static_cast<uint8_t>(m), 0});
    for (auto t : {LedTarget::Button, LedTarget::Lid}) {
        check(led_select(t)[1] == static_cast<uint8_t>(t));
        check(led_effect({t, 1, LedEffect::Direct, 100, 0, 0, {0, 0, 255}})[8] == 255);
        try {
            led_effect({t, 2, LedEffect::Direct, 100, 0, 0, {0, 0, 0}});
            return 1;
        } catch (const std::invalid_argument &) {}
    }
    try {
        led_effect({LedTarget::Keyboard, 1, LedEffect::Direct, 101, 0, 0, {0, 0, 0}});
        return 1;
    } catch (const std::invalid_argument &) {}
    try {
        led_target_mask({0xa1, 3, 0x65, 0x65, 0x83});
        return 1;
    } catch (const std::runtime_error &) {
    } // Wire-only off handling keeps saved RGB while using the advertised mode on the button.
    LedSettings button{LedTarget::Button, 1, LedEffect::Direct, 0, 0, 0, {255, 20, 80}};
    LedCaps button_caps{LedTarget::Button, 1, 0x3b};
    check(led_effect(button)[2] == 2 && led_effect(button)[6] == 255);
    check(led_wire_effect(button, button_caps) == LedReport{0xa4, 0x65, 1, 0, 0, 0, 0, 0, 0, 1, 0});
    button_caps.modes = 0x3a;
    check(led_wire_effect(button, button_caps) == LedReport{0xa4, 0x65, 2, 0, 0, 0, 0, 0, 0, 1, 0});
    button.brightness = 50;
    check(led_wire_effect(button, button_caps) == led_effect(button));
    for (auto e : {LedEffect::Direct, LedEffect::Static, LedEffect::Breathing, LedEffect::Neon})
        for (unsigned b : {0u, 25u, 50u, 100u}) {
            LedSettings settings{
                LedTarget::Button, 1, e, b, (e == LedEffect::Direct || e == LedEffect::Static) ? 0u : 3u, 0,
                {255, 20, 80}};
            auto wire = led_wire_effect(settings, button_caps);
            check(wire[3] == b);
            if (b == 0 && (e == LedEffect::Direct || e == LedEffect::Static))
                check(wire[6] == 0 && wire[7] == 0 && wire[8] == 0);
        }
    LedSettings partial{LedTarget::Keyboard, 2, LedEffect::Direct, 0, 0, 0, {255, 20, 80}};
    check(led_wire_effect(partial, c) == LedReport{0xa4, 0x21, 2, 0, 0, 0, 0, 0, 0, 2, 0});
    try {
        led_wire_effect(button, c);
        return 1;
    } catch (const std::runtime_error &) {}
    check(led_effect({LedTarget::Keyboard, 15, LedEffect::Static, 50, 0, 0, {255, 0, 255}}) ==
          LedReport{0xa4, 0x21, 2, 50, 0, 2, 255, 0, 255, 15, 0});
    for (unsigned mask : {1u, 2u, 4u, 8u})
        check(led_wire_effect({LedTarget::Keyboard, mask, LedEffect::Static, 50, 0, 0, {255, 0, 255}}, c) ==
              LedReport{0xa4, 0x21, 2, 50, 0, 2, 255, 0, 255, static_cast<uint8_t>(mask), 0});
    for (unsigned mask : {3u, 5u, 7u})
        try {
            led_effect({LedTarget::Keyboard, mask, LedEffect::Static, 50, 0, 0, {255, 0, 255}});
            return 1;
        } catch (const std::invalid_argument &) {}
    try {
        led_effect({LedTarget::Keyboard, 1, LedEffect::Breathing, 50, 3, 0, {0, 0, 0}});
        return 1;
    } catch (const std::invalid_argument &) {}
    check(led_effect({LedTarget::Button, 1, LedEffect::Static, 50, 0, 0, {0, 255, 0}}) ==
          LedReport{0xa4, 0x65, 2, 50, 0, 0, 0, 255, 0, 0, 0});
    check(led_effect({LedTarget::Lid, 1, LedEffect::Static, 100, 0, 0, {0, 255, 0}}) ==
          LedReport{0xa4, 0x83, 2, 100, 0, 0, 0, 255, 0, 0, 0});
    check(led_effect({LedTarget::Keyboard, 15, LedEffect::Breathing, 50, 5, 0, {0, 0, 0}}) ==
          LedReport{0xa4, 0x21, 4, 50, 5, 2, 0, 0, 0, 15, 0});
    check(led_effect({LedTarget::Keyboard, 15, LedEffect::Neon, 50, 5, 0, {0, 0, 0}}) ==
          LedReport{0xa4, 0x21, 5, 50, 5, 2, 0, 0, 0, 15, 0});
    check(led_effect({LedTarget::Button, 1, LedEffect::Direct, 3, 0, 0, {255, 0, 0}}) ==
          LedReport{0xa4, 0x65, 2, 3, 0, 0, 255, 0, 0, 1, 0});
    check(led_effect({LedTarget::Lid, 1, LedEffect::Direct, 50, 0, 0, {255, 0, 0}}) ==
          LedReport{0xa4, 0x83, 2, 50, 0, 0, 255, 0, 0, 1, 0});
    check(!led_supports(c, LedEffect::OperatingMode) && led_supports(c, LedEffect::Direct));
    try {
        led_effect({LedTarget::Keyboard, 15, LedEffect::OperatingMode, 0, 0, 0, {0, 0, 0}});
        return 1;
    } catch (const std::invalid_argument &) {}
    return 0;
}
