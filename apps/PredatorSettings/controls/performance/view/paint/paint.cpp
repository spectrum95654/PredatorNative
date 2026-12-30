#include "canvas.hpp"

namespace performance_popup {

void Panel::paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    const auto &a = s.shot;
    try {
        Canvas cv(dc, r, dpi, t, s.font);
        SIZE title{};
        const HGDIOBJ previous = SelectObject(dc, s.font);
        GetTextExtentPoint32W(dc, L"Rendimiento", 11, &title);
        SelectObject(dc, previous);
        const int start = (r.left + r.right - title.cx - cv.px(22)) / 2;
        gdi_engine::draw(dc, start + cv.px(8), cv.y(12), cv.px(16), gdi_engine::Glyph::Activity, t.text, t.surface);
        gdi_engine::DrawContext(dc, dpi, t).text({start + cv.px(22), cv.y(4), r.right, cv.y(20)}, L"Rendimiento",
                                                  s.font, t.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        paint_processor(cv, a, s.history);
        paint_graphics(cv, a, s.history);
        paint_processes(cv, a);
        paint_io(cv, a, s.history);
        paint_footer(cv, a);
    } catch (...) {}
}
} // namespace performance_popup
