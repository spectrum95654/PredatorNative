#include "predator/usb.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include <stdexcept>

namespace predator {
namespace {
UsbCharge read(Wmi &w) {
    return decode_usb(w.acer_call(L"APGeAction", L"GetFunction", 4, false, L"uiOutput"));
}
}

UsbCharge read_usb_charge() {
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    return read(w);
}

void set_usb_charge(UsbCharge s) {
    auto cmd = usb_command(s);
    OperationLock l;
    Wmi w(L"ROOT\\WMI");
    w.acer_call(L"APGeAction", L"SetFunction", cmd, true, L"uiOutput");
    Sleep(100);
    auto now = read(w);
    if (now.enabled != s.enabled || (s.enabled && now.cutoff != s.cutoff))
        throw std::runtime_error("USB readback mismatch");
}
}
