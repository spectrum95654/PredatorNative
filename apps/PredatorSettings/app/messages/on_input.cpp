// Desplazamiento, pestañas y deslizadores.
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_input(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_VSCROLL:
        if (!l && ui.hardware_page) {
            SCROLLINFO si{sizeof(si), SIF_TRACKPOS};
            GetScrollInfo(h, SB_VERT, &si);
            int pos = ui.system_scroll;
            switch (LOWORD(w)) {
            case SB_LINEUP:
                pos -= px(24);
                break;
            case SB_LINEDOWN:
                pos += px(24);
                break;
            case SB_PAGEUP:
                pos -= ui.system_viewport;
                break;
            case SB_PAGEDOWN:
                pos += ui.system_viewport;
                break;
            case SB_THUMBTRACK:
            case SB_THUMBPOSITION:
                pos = si.nTrackPos;
                break;
            case SB_TOP:
                pos = 0;
                break;
            case SB_BOTTOM:
                pos = ui.system_content;
                break;
            default:
                return 0;
            }
            scroll_system(h, pos);
            return 0;
        }
        return std::nullopt;
    case WM_MOUSEWHEEL:
        if (ui.hardware_page && ui.system_content > ui.system_viewport) {
            scroll_system(h, ui.system_scroll - MulDiv(GET_WHEEL_DELTA_WPARAM(w), px(72), WHEEL_DELTA));
            return 0;
        }
        return std::nullopt;
    case WM_NOTIFY: {
        if (!ui.ready || ui.updating || ui.close_pending)
            return std::nullopt;
        auto header = reinterpret_cast<NMHDR *>(l);
        if (header && header->hwndFrom == ui.devices && header->code == TCN_SELCHANGE) {
            int page = TabCtrl_GetCurSel(ui.devices);
            if (page >= 0 && page < 3)
                show_page(h, 0, page);
            return 0;
        }
        if (header && header->hwndFrom == ui.cooling.modes && header->code == TCN_SELCHANGE) {
            select_cooling_mode(h);
            return 0;
        }
        return std::nullopt;
    }
    case WM_HSCROLL: {
        auto slider = reinterpret_cast<HWND>(l);
        if (ui.hotkeys.scroll(slider, LOWORD(w)))
            return 0;
        if (slider == ui.cooling.sliders[0] || slider == ui.cooling.sliders[1]) {
            const auto code = LOWORD(w);
            queue_cooling(h, ui.cooling.request_speed(slider, false,
                                                      code == TB_ENDTRACK || code == TB_THUMBPOSITION ||
                                                          code == TB_LINEUP || code == TB_LINEDOWN ||
                                                          code == TB_PAGEUP || code == TB_PAGEDOWN ||
                                                          code == TB_TOP || code == TB_BOTTOM));
            return 0;
        }
        int page = slider_page(slider);
        if (ui.ready && !ui.updating && !ui.close_pending && page >= 0 && IsWindowEnabled(slider)) {
            auto &r = page == 0 ? ui.keyboard : ui.aux[page - 1];
            bool speed = slider == r.speed;
            auto &last = speed ? r.last_speed : r.last_brightness;
            int next = slider_pos(slider);
            if (next != last) {
                last = next;
                set_num(speed ? r.speed_value : r.brightness_value, static_cast<unsigned>(next));
                queue_rgb(h, page, !speed);
                if (ui.rgb_preview)
                    InvalidateRect(ui.rgb_preview, nullptr, FALSE);
            }
        }
        return 0;
    }
    }
    return std::nullopt;
}
}
