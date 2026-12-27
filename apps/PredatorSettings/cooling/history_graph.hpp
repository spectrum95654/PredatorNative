#pragma once
#include "temperature_history.hpp"
#include "ui/dark_ui.hpp"
#include "preferences/preferences_store.hpp"
#include "ui/ui_status.hpp"
#include <GDIChart.hpp>
#include <GDICurve.hpp>

namespace history_graph {
void paint(HDC dc, RECT rc, HFONT font, const temperature_history::History &data, int dpi, int = 0);

std::wstring range_label(unsigned seconds);

void draw_menu_button(const DRAWITEMSTRUCT &d);

bool show_menu(HWND button, temperature_history::History &data);
}
