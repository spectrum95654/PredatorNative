#include "dark_ui.hpp"

namespace dark_ui {

void set_theme(bool dark) {
    dark_mode = dark;
    theme = application_theme(dark);
    bg = theme.background;
    line = theme.border;
    fg = theme.text;
    blue = theme.accent;
}

LRESULT erase(HWND h, WPARAM w) {
    return erase_host_background(h, reinterpret_cast<HDC>(w), bg);
}

void rounded(HDC dc, RECT r, int diameter, COLORREF color, COLORREF border) {
    paint_rounded_frame(dc, r, (std::max)(1, diameter / 2), bg, color, border);
}

LRESULT colors(UINT msg, WPARAM w, LPARAM l) {
    return native_control_colors(msg, reinterpret_cast<HDC>(w), reinterpret_cast<HWND>(l));
}

HWND create_control(DWORD ex, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y,
                           int w, int h, HWND parent, HMENU menu, HINSTANCE instance, void *data) {
    const auto kind = lstrcmpiW(cls, L"COMBOBOX") == 0       ? NativeHostKind::Dropdown
                      : lstrcmpiW(cls, TRACKBAR_CLASSW) == 0 ? NativeHostKind::Slider
                      : lstrcmpiW(cls, WC_TABCONTROLW) == 0  ? NativeHostKind::Tabs
                      : lstrcmpiW(cls, L"EDIT") == 0         ? NativeHostKind::Edit
                      : lstrcmpiW(cls, L"BUTTON") == 0       ? NativeHostKind::Button
                                                             : NativeHostKind::Label;
    return create_native_control(ex, kind, text, style, x, y, w, h, parent, menu, instance, data, theme);
}

void rgb_tabs(HWND h) {
    set_tab_layout(h, false, 30);
    set_tab_icon(h, 0, predator_action_icon<PG::RgbDeviceKeyboard>);
    set_tab_icon(h, 1, predator_action_icon<PG::RgbDeviceModeButton>);
    set_tab_icon(h, 2, predator_action_icon<PG::RgbDeviceLid>);
}
}
