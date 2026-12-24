#include "nexus/providers/acer/input_protocol.hpp"
#include "nexus/providers/acer/lighting_protocol.hpp"
#include "nexus/providers/acer/config_protocol.hpp"
#include <stdexcept>
using namespace nexus;

void ck(bool b) {
    if (!b)
        throw std::runtime_error("recovered protocol test");
}

template <class F> void reject(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error("accepted invalid value");
}

int main() {
    const auto dev = L"\\\\?\\ACPI#10251749#4&1b03d6cc&0";
    ck(decode_special_key(dev, 0x75, 0xff, 3) == SpecialKey::Predator);
    ck(!decode_special_key(dev, 0x75, 0xff, 2));
    ck(!decode_special_key(L"OTHER", 0x75, 0xff, 3));
    ck(decode_special_key(dev, 0x3a, 0x14, 1) == SpecialKey::Caps);
    ck(decode_special_key(dev, 0x45, 0x90, 1) == SpecialKey::Num);
    ck(decode_special_key(dev, 0x66, 0x7e, 1) == SpecialKey::Microphone);
    uint8_t b[] = {1, 0x82, 2, 0, 0, 0, 0, 0};
    ck(decode_touchpad_event(L"ACPI\\PNP0C14\\APGe_0", b, 8) == true);
    b[2] = 0;
    ck(decode_touchpad_event(L"ACPI\\PNP0C14\\APGe_0", b, 8) == false);
    b[7] = 1;
    ck(!decode_touchpad_event(L"ACPI\\PNP0C14\\APGe_0", b, 8));
    ck(!decode_touchpad_event(L"OTHER", b, 8));
    for (auto t : {LedTarget::Keyboard, LedTarget::Button, LedTarget::Lid}) {
        LedCaps caps{t, t == LedTarget::Keyboard ? 4u : 1u, t == LedTarget::Keyboard ? 0x7fbu : 0x3bu};
        for (auto e : {LedEffect::Breathing, LedEffect::Neon}) {
            ck(led_supports(caps, e));
            auto r = led_effect({t, t == LedTarget::Keyboard ? 15u : 1u, e, 50, 3, 0, {1, 2, 3}});
            bool colored = t == LedTarget::Button && e == LedEffect::Breathing;
            ck(r == LedReport{0xa4, static_cast<uint8_t>(t), static_cast<uint8_t>(e), 50, 3,
                              static_cast<uint8_t>(t == LedTarget::Keyboard ? 2 : 0),
                              static_cast<uint8_t>(colored ? 1 : 0), static_cast<uint8_t>(colored ? 2 : 0),
                              static_cast<uint8_t>(colored ? 3 : 0),
                              static_cast<uint8_t>(t == LedTarget::Keyboard ? 15 : 0), 0});
        }
        ck(led_supports(caps, LedEffect::Wave) == (t == LedTarget::Keyboard));
    }
    for (auto e :
         {LedEffect::Wave, LedEffect::Shifting, LedEffect::Zoom, LedEffect::Meteor, LedEffect::Twinkling}) {
        auto r = led_effect({LedTarget::Keyboard, 15, e, 100, 9, 0, {1, 2, 3}});
        ck(r[2] == static_cast<uint8_t>(e) && r[9] == 15);
    }
    reject([] { led_effect({LedTarget::Lid, 1, LedEffect::Wave, 100, 3, 0, {0, 0, 0}}); });
    reject([] { led_effect({LedTarget::Button, 1, LedEffect::Neon, 100, 6, 0, {0, 0, 0}}); });
    ck(usb_command({false, 10}) == 0x1e1f04);
    ck(usb_command({true, 10}) == 0x0a0f04);
    ck(usb_command({true, 20}) == 0x140f04);
    ck(usb_command({true, 30}) == 0x1e0f04);
}
