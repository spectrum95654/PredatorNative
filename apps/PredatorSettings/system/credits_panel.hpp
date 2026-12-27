#pragma once
#include "predator_version.hpp"
#include <GDIComposite.hpp>
#include <GDIPredator.hpp>

namespace credits_panel {
void emblem(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept;

void show(HWND anchor);
}
