#pragma once
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/dark_ui.hpp>
#else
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
inline constexpr int text_px = standard_visual_metrics.text_size, help_px = font_secondary,
                     value_px = font_value, battery_px = font_battery_value;
inline bool dark_mode = false;

inline void set_theme(bool dark) {
    dark_mode = dark;
    theme = application_theme(dark);
    bg = theme.background;
    line = theme.border;
    fg = theme.text;
    blue = theme.accent;
}

inline LRESULT erase(HWND h, WPARAM w) {
    return erase_host_background(h, reinterpret_cast<HDC>(w), bg);
}

inline void rounded(HDC dc, RECT r, int diameter, COLORREF color, COLORREF border) {
    paint_rounded_frame(dc, r, (std::max)(1, diameter / 2), bg, color, border);
}

inline LRESULT colors(UINT msg, WPARAM w, LPARAM l) {
    return native_control_colors(msg, reinterpret_cast<HDC>(w), reinterpret_cast<HWND>(l));
}

using PG = PredatorGlyph;
using gdi_engine::predator_action_icon;

template <PG glyph> inline ActionPresentation action_presentation() noexcept {
    ActionPresentation p;
    p.painter = predator_action_icon<glyph>;
    return p;
}

inline HWND create_control(DWORD ex, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y,
                           int w, int h, HWND parent, HMENU menu, HINSTANCE instance, void *data) {
    const auto kind = lstrcmpiW(cls, L"COMBOBOX") == 0       ? NativeHostKind::Dropdown
                      : lstrcmpiW(cls, TRACKBAR_CLASSW) == 0 ? NativeHostKind::Slider
                      : lstrcmpiW(cls, WC_TABCONTROLW) == 0  ? NativeHostKind::Tabs
                      : lstrcmpiW(cls, L"EDIT") == 0         ? NativeHostKind::Edit
                      : lstrcmpiW(cls, L"BUTTON") == 0       ? NativeHostKind::Button
                                                             : NativeHostKind::Label;
    return create_native_control(ex, kind, text, style, x, y, w, h, parent, menu, instance, data, theme);
}

inline void rgb_tabs(HWND h) {
    set_tab_layout(h, false, 30);
    set_tab_icon(h, 0, predator_action_icon<PG::RgbDeviceKeyboard>);
    set_tab_icon(h, 1, predator_action_icon<PG::RgbDeviceModeButton>);
    set_tab_icon(h, 2, predator_action_icon<PG::RgbDeviceLid>);
}
}

#endif
