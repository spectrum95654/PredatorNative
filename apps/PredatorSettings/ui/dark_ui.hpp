#pragma once
// Compatibility layer for existing PredatorNative HWNDs, not an independent renderer.
#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>
#include <GDIUI.hpp>
#include <GDITheme.hpp>
#include <GDINativeHost.hpp>
#include <GDIControls.hpp>
#include <GDIDropdown.hpp>
#include <GDIWidgets.hpp>
#include <GDIInput.hpp>
#include <GDIAction.hpp>
#include <GDIPredator.hpp>
#include <GDIRoundedCheckbox.hpp>
#include <array>
#include <algorithm>
#include <string>

namespace dark_ui {
using namespace gdi_engine;

// The original PredatorNative light canvas is white. Use the engine's
// shared light canvas and keep every other desktop theme color unchanged.
constexpr Theme application_theme(bool dark) noexcept {
    auto t = window_theme(dark);
    if (!dark)
        t.background = light_theme().background;
    return t;
}

static_assert(application_theme(false).background == RGB(255, 255, 255));
static_assert(application_theme(true).background == window_theme(true).background);
inline auto theme = application_theme(false);
inline COLORREF bg = theme.background, line = theme.border, fg = theme.text, blue = theme.accent;
inline HardwarePalette semantic_colors() noexcept { return hardware_palette(theme, dark_mode); }
inline constexpr int text_px = standard_visual_metrics.text_size, help_px = font_secondary,
                     value_px = font_value, battery_px = font_battery_value;
inline bool dark_mode = false;

void set_theme(bool dark);

LRESULT erase(HWND h, WPARAM w);

void rounded(HDC dc, RECT r, int diameter, COLORREF color, COLORREF border);

LRESULT colors(UINT msg, WPARAM w, LPARAM l);

using PG = PredatorGlyph;
using gdi_engine::predator_action_icon;

template <PG glyph> inline ActionPresentation action_presentation() noexcept {
    ActionPresentation p;
    p.painter = predator_action_icon<glyph>;
    return p;
}

HWND create_control(DWORD ex, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y,
                           int w, int h, HWND parent, HMENU menu, HINSTANCE instance, void *data);

void rgb_tabs(HWND h);
}
