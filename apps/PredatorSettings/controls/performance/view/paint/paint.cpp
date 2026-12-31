#include "canvas.hpp"

namespace performance_popup {

void Panel::paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    const auto &a = s.shot;
    try {
        Canvas cv(dc, r, dpi, t, s.font);
        paint_processor(cv, a, s.history);
        paint_graphics(cv, a, s.history, s.integrated);
        paint_processes(cv, a);
        paint_io(cv, a, s.history);
        paint_footer(cv, a);
    } catch (...) {}
}
} // namespace performance_popup
