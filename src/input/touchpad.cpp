#include "predator/input/touchpad.hpp"
#include <windows.h>

namespace predator {
std::optional<TouchpadSnapshot> windows_touchpad_snapshot() noexcept {
    // Win11 24H2 SPI_GETTOUCHPADPARAMETERS, documented V1 layout (11 DWORDs).
    // Using the explicit fixed-width ABI keeps older SDKs compatible.
    struct Parameters {
        DWORD version, contacts, legacy, system_flags, settings_flags, sensitivity, speed, feedback, force,
            right_width, right_height;
    };

    static_assert(sizeof(Parameters) == 44);
    Parameters p{};
    p.version = 1;
    if (!SystemParametersInfoW(0x00AE, sizeof(p), &p, 0) || !(p.system_flags & 1u))
        return {};
    // Bit 2: external mouse present. Bit 3: touchpad enabled.
    return TouchpadSnapshot{(p.system_flags & 8u) != 0, (p.system_flags & 4u) != 0};
}

std::optional<bool> windows_touchpad_enabled() noexcept {
    const auto snapshot = windows_touchpad_snapshot();
    if (!snapshot)
        return {};
    return snapshot->enabled;
}

bool send_windows_touchpad_toggle() noexcept {
    constexpr WORD keys[] = {VK_LCONTROL, VK_LWIN, VK_F24};
    INPUT input[6]{};
    for (unsigned i = 0; i < 6; ++i) {
        input[i].type = INPUT_KEYBOARD;
        input[i].ki.wVk = keys[i < 3 ? i : 5 - i];
        input[i].ki.dwFlags = i < 3 ? 0 : KEYEVENTF_KEYUP;
    }
    return SendInput(6, input, sizeof(INPUT)) == 6;
}

std::optional<bool> touchpad_registry_reference() {
    DWORD value = 0, n = sizeof(value);
    auto e = RegGetValueW(HKEY_CURRENT_USER,
                          L"Software\\Microsoft\\Windows\\CurrentVersion\\PrecisionTouchPad\\Status",
                          L"Enabled", RRF_RT_REG_DWORD, nullptr, &value, &n);
    if (e != ERROR_SUCCESS || value > 1)
        return {};
    return value == 1;
}
}

#include "predator/wmi/wmi.hpp"
#include <algorithm>
#include <stdexcept>

namespace predator {
struct TouchpadMonitor::Impl {
    wmi::Subscription subscription;
};

TouchpadMonitor::TouchpadMonitor(HWND h, UINT msg) {
    if (!IsWindow(h) || msg < WM_APP || msg > 0xbfff)
        throw std::invalid_argument("Invalid touchpad receiver");
    impl_ = std::make_unique<Impl>();
    impl_->subscription =
        wmi::subscribe(wmi::Namespace::Wmi, L"SELECT * FROM APGeEvent", [h, msg](const wmi::Object &event) {
            const auto instance = event.text(L"InstanceName");
            const auto *detail = event.bytes(L"EventDetail");
            if (!detail || detail->size() != 8)
                return;
            uint8_t b[8]{};
            std::copy(detail->begin(), detail->end(), b);
            if (const auto state = decode_touchpad_event(instance, b, 8))
                PostMessageW(h, msg, *state ? 1 : 0, 0);
        });
}

TouchpadMonitor::~TouchpadMonitor() = default;
}
