#include "../../../cpu_energy.hpp"

namespace cpu_energy {

int Panel::px(int n) const {
    return MulDiv(n, dpi, 96);
}

HWND Panel::add(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int code) {
    if (lstrcmpiW(cls, L"STATIC") == 0)
        style |= SS_CENTERIMAGE;
    auto c = dark_ui::create_control(
        0, cls, txt, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), panel,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(code)), GetModuleHandleW(nullptr), nullptr);
    if (!c)
        throw std::runtime_error("CPU control");
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    gdi_engine::attach_native_control(c, cls, style);
    if (gdi_engine::is_rounded_dropdown(c))
        gdi_engine::place(c, px(x), px(y), px(w), px(code == 1 ? 30 : 23));
    return c;
}

LRESULT CALLBACK Panel::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto p = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_NCCREATE) {
        p = static_cast<Panel *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
    }
    if (p)
        try {
            if (m == WM_ERASEBKGND)
                return dark_ui::erase(h, w);
            if (m == WM_PAINT) {
                gdi_engine::PaintScope ps(h);
                gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) { p->paint_locked(dc); });
                return 0;
            }
            if (m == gdi_engine::gdi_engine_theme_changed() || m == WM_THEMECHANGED ||
                m == WM_SYSCOLORCHANGE) {
                InvalidateRect(h, nullptr, TRUE);
                return 0;
            }
            if (m == WM_TIMER && w == live_timer) {
                p->refresh_live();
                return 0;
            }
            if (m == WM_DESTROY)
                KillTimer(h, live_timer);
            if (m == WM_COMMAND) {
                p->command(LOWORD(w), HIWORD(w));
                return 0;
            }
            if (m == WM_CTLCOLORSTATIC || m == WM_CTLCOLOREDIT || m == WM_CTLCOLORLISTBOX ||
                m == WM_CTLCOLORBTN)
                return dark_ui::colors(m, w, l);
        } catch (...) {
            ui_status::show(h, L"No se pudo aplicar la configuración energética. Revisa los valores.");
            return 0;
        }
    return DefWindowProcW(h, m, w, l);
}

void Panel::show(bool visible) {
    if (!panel)
        return;
    if (visible && !IsWindowVisible(panel)) {
        ready = false;
        defaults_valid = false;
        try {
            config = preferences_store::load().cpu;
            auto scheme = active();
            auto current = read(scheme, false);
            try {
                defaults = read(scheme, true);
                defaults_valid = true;
            } catch (...) {}
            selected = config.selected;
            bool matched = false;
            for (unsigned i = 0; i < 9; ++i) {
                if (i == 0 && !defaults_valid)
                    continue;
                auto v = i == 0 ? defaults : i < 7 ? cpu_presets::presets[i] : config.custom[i - 7];
                if (cpu_presets::matches(v, current)) {
                    selected = i;
                    matched = true;
                    break;
                }
            }
            if (!matched)
                ui_status::show(panel, L"El plan activo no coincide con un perfil guardado");
            ready = true;
        } catch (...) {
            ui_status::show(panel, L"Parámetros de energía no disponibles");
        }
        SendMessageW(combo, CB_SETCURSEL, selected, 0);
        populate();
    }
    ShowWindow(panel, visible ? SW_SHOW : SW_HIDE);
    if (visible) {
        refresh_live();
        SetTimer(panel, live_timer, 2000, nullptr);
    } else
        KillTimer(panel, live_timer);
}
} // namespace cpu_energy
