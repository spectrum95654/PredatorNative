#include "../../cooling_panel.hpp"

namespace cooling_panel {

void Panel::draw_switch(const DRAWITEMSTRUCT &d) {
    const int i = static_cast<int>(d.CtlID) - auto_id;
    gdi_engine::paint_host_toggle(d, state &&
                                         !(predator::cooling::manual_mask(state->behavior) & (1u << i)));
}

int Panel::graph_top() const {
    return rpm_top + (manual() ? 52 : 34) + gap;
}

void Panel::paint(HWND h) {
    gdi_engine::PaintScope ps(h);
    gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) {
        RECT rc{};
        GetClientRect(h, &rc);
        if (!thermal_view) {
            for (int i = 0; i < 2; ++i) {
                int x = 16 + 296 * i;
                dark_ui::rounded(dc,
                                 {px(x), px(rpm_top), px(x + 290), px(rpm_top + (manual() ? 52 : 34))},
                                 px(8), dark_ui::bg, dark_ui::line);
            }
            history_graph::paint(dc,
                                 {px(16), px(graph_top()),
                                  (std::max)(px(17), static_cast<int>(rc.right) - px(16)),
                                  (std::max)(px(graph_top() + 1), static_cast<int>(rc.bottom) - px(gap))},
                                 font, history, dpi, 42);
        }
    });
}
} // namespace cooling_panel
