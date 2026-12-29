#include "canvas.hpp"

namespace performance_popup {
using namespace gdi_engine;

Canvas::Canvas(HDC dc_, RECT r_, unsigned dpi_, const Theme &t_, HFONT font_)
    : dc(dc_), r(r_), dpi(dpi_), t(t_), font(font_), c(dc_, dpi_, t_),
      width(MulDiv(r_.right - r_.left, 96, static_cast<int>(dpi_))), half((width - 8) / 2) {}

int Canvas::px(int n) const {
    return scale(n, dpi);
}

int Canvas::x(int n) const {
    return r.left + px(n);
}

int Canvas::y(int n) const {
    return r.top + px(n);
}

void Canvas::text(int left, int top, int w, const std::wstring &value, COLORREF color, UINT align) {
    c.text({x(left), y(top), x(left + w), y(top + 16)}, value.c_str(), font, color,
           align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

void Canvas::row(int left, int top, int w, const std::wstring &label, const std::wstring &value) {
    text(left, top, w, label, t.muted);
    text(left, top, w, value, t.text, DT_RIGHT);
}

void Canvas::bar(int left, int top, int w, unsigned percent, COLORREF color) {
    fill(dc, {x(left), y(top), x(left + w), y(top + 5)}, t.border);
    fill(dc, {x(left), y(top), x(left) + MulDiv(px(w), (std::min)(percent, 100u), 100), y(top + 5)},
         color == CLR_INVALID ? t.accent : color);
}

void Canvas::box(int left, int top, int w, int h) {
    paint_rounded_frame(dc, {x(left), y(top), x(left + w), y(top + h)}, px(4), t.surface, t.surface,
                        t.border);
}

void Canvas::head(int left, int top, Glyph g, const wchar_t *name) {
    draw(dc, x(left + 16), y(top + 14), px(16), g, t.text, t.surface);
    text(left + 30, top + 6, 190, name, t.text);
}

COLORREF Canvas::heat(const std::optional<unsigned> &value) const {
    return value && *value >= 90 ? RGB(232, 72, 72) : value && *value >= 80 ? RGB(224, 150, 32) : t.text;
}
} // namespace performance_popup
