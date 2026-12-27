#include "settings_model.hpp"

namespace predator::settings {

void BatteryRefresh::request(bool visible) noexcept {
    if (visible)
        pending = true;
}

void BatteryRefresh::cancel() noexcept {
    pending = false;
}

bool BatteryRefresh::take(bool visible, bool available, bool busy, bool closing) noexcept {
    if (!visible || closing) {
        cancel();
        return false;
    }
    if (!pending || !available || busy)
        return false;
    pending = false;
    return true;
}

MuxMode mux_mode(int i) {
    if (!valid(Field::Mux, i))
        throw std::invalid_argument("MUX selection");
    return static_cast<MuxMode>(i + 1);
}

int mux_index(MuxMode m) {
    const int i = static_cast<int>(m) - 1;
    if (!valid(Field::Mux, i))
        throw std::runtime_error("Unknown MUX state");
    return i;
}

UsbCharge usb_mode(int i) {
    if (!valid(Field::Usb, i))
        throw std::invalid_argument("USB selection");
    return {i != 0, static_cast<unsigned>(i * 10)};
}

int usb_index(UsbCharge s) {
    if (s.enabled && s.cutoff != 10 && s.cutoff != 20 && s.cutoff != 30)
        throw std::runtime_error("Unknown USB cutoff");
    return s.enabled ? static_cast<int>(s.cutoff / 10) : 0;
}
}
