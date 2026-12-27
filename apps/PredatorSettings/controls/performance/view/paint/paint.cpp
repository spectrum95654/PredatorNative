#include "canvas.hpp"

namespace performance_popup {

void Panel::paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    const auto &a = s.shot;
    try {
        Canvas cv(dc, r, dpi, t, s.font);
        cv.head(0, 0, gdi_engine::Glyph::Activity, L"Rendimiento");
        paint_processor(cv, a);
        paint_graphics(cv, a);
        paint_processes(cv, a);
        paint_io(cv, a);
        paint_footer(cv, a);
    } catch (...) {}
}
} // namespace performance_popup
