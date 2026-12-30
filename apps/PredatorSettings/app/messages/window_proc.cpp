// Mensajes de la ventana principal.
#include "handlers.hpp"

namespace app {
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    try {
        LRESULT frame_result{};
        if (gdi_engine::window_frame_message(h, msg, w, l, frame_result))
            return frame_result;
        for (auto handler : {messages::on_header, messages::on_focus, messages::on_visibility, messages::on_services, messages::on_power_timers, messages::on_input, messages::on_commands, messages::on_drawing, messages::on_close}) {
            if (auto result = handler(h, msg, w, l))
                return *result;
        }
        switch (msg) {
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            return dark_ui::colors(msg, w, l);
        case WM_CREATE:
            make_ui(h);
            return 0;
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);

        case WM_PAINT:
            if (ui.hotkeys_page) {
                gdi_engine::PaintScope ps(h);
                gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) { ui.hotkeys.paint(dc); });
                return 0;
            }
            break;
        case WM_SETTINGCHANGE:
            // El tema cambió desde Windows.
            if (ui.ready && !ui.close_pending && l &&
                wcscmp(reinterpret_cast<const wchar_t *>(l), L"ImmersiveColorSet") == 0) {
                if (auto dark = windows_theme::read_dark())
                    apply_theme(h, *dark);
            }
            break;
        }
    } catch (const std::exception &) {
        if (msg == WM_CREATE)
            return -1;
        if (ui.close_pending) {
            DestroyWindow(h);
            return 0;
        }
        ui_status::show(h, L"No se pudo completar la operación");
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
} // namespace app
