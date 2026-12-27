#pragma once
#include "system_info.hpp"
#include <GDIPredator.hpp>

// Fixed system page card: processor on top, then device / memory, then graphics / screen.
namespace hardware_card {
inline constexpr int width = 586, height = 424; // DIP

void paint(HDC dc, RECT bounds, unsigned dpi, const gdi_engine::Theme &t, HFONT font,
                  const system_info::Info &a);
}
