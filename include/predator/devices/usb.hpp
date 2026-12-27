#pragma once
#include "predator/protocol/config_protocol.hpp"

namespace predator {
UsbCharge read_usb_charge();
void set_usb_charge(UsbCharge);
}
