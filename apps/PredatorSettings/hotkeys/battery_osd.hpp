#pragma once
#include "predator/protocol/power_protocol.hpp"

// Power-source identification and labels remain application data.
// GDIEngine receives the resolved label and renders the reusable battery OSD.
namespace battery_osd {
enum class Source : unsigned { Battery, Charger, UsbPd, Plugged };
inline constexpr unsigned duration_ms = 2000;
const wchar_t *name(Source source);
}
