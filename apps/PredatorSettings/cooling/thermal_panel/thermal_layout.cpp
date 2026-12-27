#include "cooling/thermal_panel.hpp"

namespace thermal_panel {

void Panel::update_hint(bool running) {
    if (!panel || !IsWindowVisible(panel))
        return;
    std::wstring text = history_view ? (L"Historial de temperaturas · " +
                                        history_graph::range_label(history ? history->range : 300))
                                     : (running ? L"Control térmico activo · Detener para editar"
                                                : L"2 clics: añadir · Der.: borrar · Arrastrar");
    ui_status::context(panel, text.c_str());
}

void Panel::update_view() {
    ShowWindow(channel_cpu, history_view ? SW_HIDE : SW_SHOW);
    ShowWindow(channel_gpu, history_view ? SW_HIDE : SW_SHOW);
    ShowWindow(edit_label, history_view ? SW_HIDE : SW_SHOW);
    update_hint(active());
    InvalidateRect(view_curve, nullptr, FALSE);
    InvalidateRect(view_history, nullptr, FALSE);
    gdi_engine::set_curve_editor_alternate(graph, history_view && history ? paint_history : nullptr,
                                           this);
}

void Panel::layout_options() {
    if (!panel)
        return;
    for (auto c : options)
        ShowWindow(c, expanded ? SW_SHOW : SW_HIDE);
    ShowWindow(name, SW_HIDE);
    RECT client{};
    GetClientRect(panel, &client);
    SetWindowPos(
        graph, nullptr, px(16), px(graph_top()), (std::max)(1, static_cast<int>(client.right) - px(32)),
        predator::settings::layout::graph_extent(static_cast<int>(client.bottom), px(graph_top()),
                                                 px(predator::settings::layout::vertical_gap)),
        SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(graph, nullptr, FALSE);
    InvalidateRect(gear, nullptr, FALSE);
}

void Panel::resize_viewport(int h, int width) {
    if (!panel)
        return;
    viewport = (std::max)(1, h);
    RECT rc{};
    GetClientRect(panel, &rc);
    if (width <= 0)
        width = static_cast<int>(rc.right);
    if (rc.bottom != viewport || rc.right != width) {
        SetWindowPos(panel, nullptr, 0, 0, width, viewport, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        layout_options();
    }
}

void Panel::status_text(const wchar_t *value) {
    if (last_status == value)
        return;
    last_status = value;
    if (panel && IsWindowVisible(panel))
        ui_status::show(panel, value);
}

HWND Panel::add(const wchar_t *cls, const wchar_t *label, DWORD style, int x, int y, int w, int h, int id) {
    if (lstrcmpiW(cls, L"STATIC") == 0)
        style |= SS_CENTERIMAGE;
    auto c = dark_ui::create_control(
        0, cls, label, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), panel,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!c)
        throw std::runtime_error("Thermal control");
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    gdi_engine::attach_native_control(c, cls, style);
    return c;
}

int Panel::text_width(const wchar_t *t) const {
    HDC dc = GetDC(panel);
    if (!dc)
        return 80;
    auto old = SelectObject(dc, font);
    SIZE z{};
    GetTextExtentPoint32W(dc, t, lstrlenW(t), &z);
    SelectObject(dc, old);
    ReleaseDC(panel, dc);
    return MulDiv(z.cx, 96, dpi) + 1;
}

std::wstring Panel::wide(const std::string &s) {
    if (s.empty())
        return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()),
                                nullptr, 0);
    if (!n)
        throw std::runtime_error("UTF-8 profile name");
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), out.data(),
                        n);
    return out;
}

std::string Panel::utf8(HWND h) {
    wchar_t s[33]{};
    int n = GetWindowTextW(h, s, 33);
    if (!n)
        throw std::runtime_error("Empty profile name");
    int len = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s, n, nullptr, 0, nullptr, nullptr);
    if (!len)
        throw std::runtime_error("Invalid profile name");
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s, n, out.data(), len, nullptr, nullptr);
    return out;
}
}
