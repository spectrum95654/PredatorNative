// Utilidades de controles Win32.
#include "app/app.hpp"

namespace app {
int px(int n) {
    return MulDiv(n, ui.dpi, 96);
}

HWND control(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h,
             int id, DWORD ex) {
    auto hnd = dark_ui::create_control(
        ex, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!hnd)
        throw std::runtime_error("Cannot create control");
    SendMessageW(hnd, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
    gdi_engine::attach_native_control(hnd, cls, style);
    if (ui.collect_rgb_controls)
        ui.rgb_controls.push_back(hnd);
    return hnd;
}

void add(HWND c, const wchar_t *s) {
    SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
}

void select(HWND c, int n) {
    SendMessageW(c, CB_SETCURSEL, n, 0);
}

int selected(HWND c) {
    return static_cast<int>(SendMessageW(c, CB_GETCURSEL, 0, 0));
}

void set_num(HWND h, unsigned n) {
    wchar_t old[16]{};
    GetWindowTextW(h, old, 16);
    auto value = std::to_wstring(n);
    if (value != old)
        SetWindowTextW(h, value.c_str());
}

std::wstring text(HWND h) {
    int n = GetWindowTextLengthW(h);
    if (n < 0 || n > 64)
        throw std::invalid_argument("Input too long");
    std::wstring s(static_cast<size_t>(n) + 1, L'\0');
    GetWindowTextW(h, s.data(), n + 1);
    s.resize(n);
    return s;
}

void set_color(HWND h, LedColor c) {
    wchar_t b[7]{};
    swprintf_s(b, L"%02X%02X%02X", unsigned(c.r), unsigned(c.g), unsigned(c.b));
    SetWindowTextW(h, b);
}

void visible(HWND h, bool yes) {
    if (h && ((GetWindowLongPtrW(h, GWL_STYLE) & WS_VISIBLE) != 0) != yes)
        ShowWindow(h, yes ? SW_SHOW : SW_HIDE);
}

int slider_pos(HWND h) {
    auto n = static_cast<int>(SendMessageW(h, TBM_GETPOS, 0, 0));
    return h == ui.keyboard.brightness ? n * 25 : n;
}

void slider_set(HWND h, unsigned n) {
    SendMessageW(h, TBM_SETPOS, TRUE, h == ui.keyboard.brightness ? rgb::keyboard_brightness(n) / 25 : n);
}

void slider_range(HWND h, unsigned lo, unsigned hi) {
    SendMessageW(h, TBM_SETRANGEMIN, FALSE, lo);
    SendMessageW(h, TBM_SETRANGEMAX, TRUE, hi);
    SendMessageW(h, TBM_SETTICFREQ, 1, 0);
    SendMessageW(h, TBM_SETPAGESIZE, 0, 1);
}
} // namespace app
