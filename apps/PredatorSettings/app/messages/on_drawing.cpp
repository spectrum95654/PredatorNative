// Dibujo de controles propios.
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_drawing(HWND, UINT msg, WPARAM, LPARAM l) {
    switch (msg) {
    case WM_DRAWITEM: {
        auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
        int id = static_cast<int>(d.CtlID);
        if (id >= MODULE && id < MODULE + 6) {
            draw_module(d);
            return TRUE;
        }
        if (ui.hotkeys.draw(d))
            return TRUE;
        if (id == TIMER_SWITCH) {
            draw_timer(d);
            return TRUE;
        }
        if (id == RGB_POWER) {
            gdi_engine::paint_host_toggle(d, !ui.saved.muted);
            return TRUE;
        }
        if (id == 203) {
            draw_direction(d);
            return TRUE;
        }
        if (id == RGB_PREVIEW) {
            draw_rgb_preview(d);
            return TRUE;
        }
        if (id >= PICK_ZONE && id < PICK_ZONE + 4) {
            draw_color(d, ui.zone_color[id - PICK_ZONE]);
            return TRUE;
        }
        if (id >= RGB_QUICK && id < RGB_QUICK + 8) {
            draw_quick_color(d, id - RGB_QUICK);
            return TRUE;
        }
        if (id >= PICK_AUX && id < PICK_AUX + 2) {
            draw_color(d, ui.aux[id - PICK_AUX].color);
            return TRUE;
        }
        return std::nullopt;
    }
    }
    return std::nullopt;
}
}
