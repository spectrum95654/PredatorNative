#include "../../cooling_panel.hpp"

namespace cooling_panel {

int Panel::px(int n) const {
    return MulDiv(n, dpi, 96);
}

HWND Panel::add(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int id) {
    if (lstrcmpiW(cls, L"STATIC") == 0)
        style |= SS_CENTERIMAGE;
    auto c = dark_ui::create_control(
        0, cls, txt, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), panel,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!c)
        throw std::runtime_error("Cooling control");
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    gdi_engine::attach_native_control(c, cls, style);
    return c;
}

LRESULT CALLBACK Panel::proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCCREATE) {
        auto c = reinterpret_cast<CREATESTRUCTW *>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(c->lpCreateParams));
    }
    auto self = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (msg) {
    case WM_PAINT:
        if (self) {
            self->paint(h);
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return dark_ui::erase(h, w);
    case WM_SIZE:
        if (self)
            InvalidateRect(h, nullptr, FALSE);
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORBTN:
        return dark_ui::colors(msg, w, l);
    case WM_DRAWITEM:
        if (self) {
            auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
            if (d.CtlID == range_id) {
                history_graph::draw_menu_button(d);
                return TRUE;
            }
            if (d.CtlID >= auto_id && d.CtlID < auto_id + 2) {
                self->draw_switch(d);
                return TRUE;
            }
        }
        break;
    case WM_COMMAND:
        if (self && LOWORD(w) >= mode_id && LOWORD(w) < mode_id + 4 && HIWORD(w) == BN_CLICKED) {
            if (self->updating || (!self->thermal_view && self->blocked))
                return 0;
            const int i = LOWORD(w) - mode_id;
            if (i == self->mode_selection)
                return 0;
            self->mode_selection = i;
            NMHDR n{self->modes, mode_id, TCN_SELCHANGE};
            SendMessageW(GetParent(h), WM_NOTIFY, mode_id, reinterpret_cast<LPARAM>(&n));
            return 0;
        }
        if (self && LOWORD(w) == range_id && HIWORD(w) == BN_CLICKED) {
            if (history_graph::show_menu(self->range, self->history)) {
                self->update_history_hint();
                self->redraw_history();
                SendMessageW(GetParent(h), WM_APP + 183, 0, 0);
            }
            return 0;
        }
        return SendMessageW(GetParent(h), msg, w, l);
    case WM_NOTIFY:
    case WM_HSCROLL:
        return SendMessageW(GetParent(h), msg, w, l);
    }
    return DefWindowProcW(h, msg, w, l);
}

void Panel::create(HWND p, HFONT f, HFONT values, HFONT help, int d, int top) {
    font = f;
    dpi = d;
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hbrBackground = nullptr;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"PredatorSettings.CoolingPanel";
    if (!RegisterClassW(&wc))
        throw std::runtime_error("Cooling class");
    panel = CreateWindowExW(
        WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0,
        px(top), px(predator::settings::layout::width), px(height()), p, nullptr, wc.hInstance, this);
    if (!panel)
        throw std::runtime_error("Cooling panel");
    const wchar_t *mode_names[] = {L"Automático", L"Máximo", L"Personalizado", L"Térmico"};
    for (int i = 0; i < 4; ++i) {
        auto c = mode_buttons[i] =
            gdi_engine::create_action_button(panel, mode_id + i, mode_names[i], mode_presentation(i));
        if (!c)
            throw std::runtime_error("Cooling mode");
        gdi_engine::place(c, px(16 + 137 * i), px(0), px(131), px(30));
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    modes = mode_buttons[0];
    for (int i = 0; i < 2; ++i) {
        int x = 26 + 296 * i;
        rpm_labels[i] = add(L"STATIC", i ? L"GPU" : L"CPU", 0, x, rpm_top + 2, 55, 30);
        rpms[i] = add(L"STATIC", L"— RPM", SS_RIGHT, x + 63, rpm_top + 2, 205, 30);
        SendMessageW(rpms[i], WM_SETFONT, reinterpret_cast<WPARAM>(values), TRUE);
        sliders[i] =
            add(TRACKBAR_CLASSW, L"", TBS_NOTICKS | WS_TABSTOP, x, manual_top, 117, 24, cpu_id + i);
        SendMessageW(sliders[i], TBM_SETRANGEMIN, FALSE, 0);
        SendMessageW(sliders[i], TBM_SETRANGEMAX, TRUE, 100);
        SendMessageW(sliders[i], TBM_SETPAGESIZE, 0, 1);
        edits[i] = add(L"EDIT", L"100", ES_NUMBER | ES_CENTER | WS_TABSTOP, x + 120, manual_top, 42, 24,
                       cpu_edit_id + i);
        SendMessageW(edits[i], EM_SETLIMITTEXT, 3, 0);
        labels[i] = add(L"STATIC", L"%", 0, x + 165, manual_top, 15, 24);
        auto_labels[i] = add(L"STATIC", L"AUTO", 0, x + 185, manual_top, 43, 24);
        autos[i] = add(L"BUTTON", i ? L"GPU automático" : L"CPU automático", BS_OWNERDRAW | WS_TABSTOP,
                       x + 228, manual_top + 2, 40, 20, auto_id + i);
    }
    range = add(L"BUTTON", L"Intervalo del historial y cierre", BS_OWNERDRAW | WS_TABSTOP, 566, 0, 36, 30,
                range_id);
    (void)help;
    sync();
}

int Panel::height() const {
    return predator::settings::layout::cooling_height;
}

void Panel::resize_viewport(int h, int width) {
    viewport = (std::max)(1, h);
    if (panel) {
        RECT rc{};
        GetClientRect(panel, &rc);
        const int actual = thermal_view ? px(mode_height) : viewport;
        if (width <= 0)
            width = static_cast<int>(rc.right);
        if (rc.bottom != actual || rc.right != width) {
            SetWindowPos(panel, nullptr, 0, 0, width, actual, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(panel, nullptr, FALSE);
        }
    }
}

void Panel::show(bool b) {
    if (b == shown)
        return;
    if (b) {
        try {
            remembered = preferences_store::load().cooling;
        } catch (...) {}
    }
    shown = b;
    if (panel) {
        ShowWindow(panel, b ? SW_SHOW : SW_HIDE);
        if (b)
            update_history_hint();
    }
}
} // namespace cooling_panel
