// Foco y comandos de la ventana.
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_focus(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_ACTIVATE:
        if (LOWORD(w) != WA_INACTIVE)
            ui.activation_armed = true;
        else
            queue_focus_close(h);
        return std::nullopt;
    case focus_close_message:
        ui.focus_close_pending = false;
        if (close_on_focus_loss() && GetAncestor(GetForegroundWindow(), GA_ROOTOWNER) != h)
            SendMessageW(h, WM_CLOSE, 0, 0);
        return 0;
    case WM_ACTIVATEAPP:
        if (!w)
            queue_focus_close(h);
        return std::nullopt;
    case WM_SYSKEYDOWN:
        if (w == VK_F4 && (l & (1L << 29))) {
            PostMessageW(h, WM_CLOSE, 0, 0);
            return 0;
        }
        return std::nullopt;
    case WM_SYSCOMMAND:
        if ((w & 0xfff0) == SC_MOVE || (w & 0xfff0) == SC_SIZE)
            return 0;
        if ((w & 0xfff0) == SC_MINIMIZE) {
            PostMessageW(h, WM_CLOSE, 0, 0);
            return 0;
        }
        return std::nullopt;
    }
    return std::nullopt;
}
}
