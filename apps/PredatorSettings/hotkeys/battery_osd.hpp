#pragma once
#include "predator/protocol/power_protocol.hpp"
#include <GDIOsd.hpp>
#include <cwchar>

// Charger OSD: same frame, metrics, font and battery icons as GDIEngine's OSD,
// with the power source as second line (gdi_engine::paint_osd has a fixed text).
namespace battery_osd {
enum class Source : unsigned { Battery, Charger, UsbPd, Plugged };

inline constexpr unsigned duration_ms = 2000;

constexpr int pack(unsigned percent, Source source, bool dark) noexcept {
    return static_cast<int>((percent & 127u) | (static_cast<unsigned>(source) << 7) | (dark ? 0x200u : 0u));
}

const wchar_t *name(Source source);

// gdi_engine::TextToast::IconPainter
void paint(HDC dc, RECT r, unsigned dpi, int state);
}
