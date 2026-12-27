#include "predator/lighting/keyboard.hpp"
#include "predator/input/hid.hpp"
#include "predator/core/platform.hpp"
#include <stdexcept>
#include <string>
#include <ostream>

namespace predator {
LockKeys lock_keys_for_current_thread() {
    return {(GetKeyState(VK_CAPITAL) & 1) != 0, (GetKeyState(VK_NUMLOCK) & 1) != 0};
}
}

namespace predator {
RawLockKeyMonitor::RawLockKeyMonitor(HWND receiver) {
    if (!IsWindow(receiver))
        throw std::invalid_argument("Raw input receiver");
    RAWINPUTDEVICE device{1, 6, RIDEV_INPUTSINK, receiver};
    if (!RegisterRawInputDevices(&device, 1, sizeof(device)))
        throw std::runtime_error("Raw keyboard registration failed");
}

RawLockKeyMonitor::~RawLockKeyMonitor() {
    RAWINPUTDEVICE device{1, 6, RIDEV_REMOVE, nullptr};
    RegisterRawInputDevices(&device, 1, sizeof(device));
}

std::optional<SpecialKey> RawLockKeyMonitor::special_released(LPARAM input) {
    RAWINPUT raw{};
    UINT size = sizeof(raw);
    auto n =
        GetRawInputData(reinterpret_cast<HRAWINPUT>(input), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER));
    if (n == static_cast<UINT>(-1) || n < sizeof(RAWINPUTHEADER) + sizeof(RAWKEYBOARD) ||
        raw.header.dwType != RIM_TYPEKEYBOARD || !raw.header.hDevice)
        return {};
    const auto &key = raw.data.keyboard;
    if (!(key.Flags & RI_KEY_BREAK) ||
        !((key.MakeCode == 0x3a && key.VKey == VK_CAPITAL) ||
          (key.MakeCode == 0x45 && key.VKey == VK_NUMLOCK) || (key.MakeCode == 0x66 && key.VKey == 0x7e) ||
          (key.MakeCode == 0x75 && key.VKey == 0xff)))
        return {};
    wchar_t path[512]{};
    UINT len = 512;
    auto r = GetRawInputDeviceInfoW(raw.header.hDevice, RIDI_DEVICENAME, path, &len);
    if (r == static_cast<UINT>(-1) || r >= 512)
        return {};
    const auto &k = raw.data.keyboard;
    return decode_special_key(path, k.MakeCode, k.VKey, k.Flags);
}
}
