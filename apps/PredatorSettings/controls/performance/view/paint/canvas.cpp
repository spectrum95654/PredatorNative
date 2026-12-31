#include "canvas.hpp"

namespace performance_popup {
Canvas::Canvas(HDC dc_, RECT r_, unsigned dpi_, const gdi_engine::Theme &t_, HFONT font_)
    : gdi_engine::PaintCanvas(dc_, r_, dpi_, t_, font_),
      width(MulDiv(r_.right - r_.left, 96, static_cast<int>(dpi_ ? dpi_ : 96))),
      half((width - 8) / 2) {}

COLORREF Canvas::heat(const std::optional<unsigned> &value) const {
    using gdi_engine::NoticeKind;
    if (!value || *value < 80)
        return t.text;
    return gdi_engine::notice_ink(t, *value >= 90 ? NoticeKind::Error : NoticeKind::Warning);
}
} // namespace performance_popup
