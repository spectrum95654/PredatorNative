#pragma once
#include "predator/protocol/power_protocol.hpp"
#include <GDIOsd.hpp>
#include <cwchar>

// Charger OSD: same frame, metrics, font and battery icons as GDIEngine's OSD,
// with the power source as second line (gdi_engine::paint_osd has a fixed text).
namespace battery_osd {
enum class Source : unsigned { Battery, Charger, UsbPd, Plugged };

inline constexpr unsigned duration_ms = 2000;

constexpr int pack(unsigned percent, Source source, bool dark) noexcept {
    return static_cast<int>((percent & 127u) | (static_cast<unsigned>(source) << 7) | (dark ? 0x200u : 0u));
}

inline const wchar_t *name(Source source) {
    if (source == Source::Charger)
        return predator::power_source_name(predator::PowerSource::AC);
    if (source == Source::UsbPd)
        return predator::power_source_name(predator::PowerSource::UsbPd);
    if (source == Source::Battery)
        return L"En batería";
    return L"Cargador"; // conectado, pero el EC no confirmó el tipo
}

// gdi_engine::TextToast::IconPainter
inline void paint(HDC dc, RECT r, unsigned dpi, int state) {
    using namespace gdi_engine;
    const unsigned percent = static_cast<unsigned>(state) & 127u;
    const auto source = static_cast<Source>((static_cast<unsigned>(state) >> 7) & 3u);
    const auto t = effective_window_theme((state & 0x200) != 0);
    const int size = scale(static_cast<int>(osd_width), dpi);
    auto p = [&](int n) { return MulDiv(n, size, static_cast<int>(osd_width)); };
    const int cx = (r.left + r.right) / 2, top = (r.top + r.bottom - size) / 2;
    paint_rounded_frame(dc, r, p(static_cast<int>(osd_radius)), t.background, t.surface, t.border);
    {
        GlyphCanvas canvas(dc, cx, top + p(osd_icon_center_y), p(osd_device_icon_size), t.text, t.surface);
        if (source == Source::Battery)
            technical_geometry::battery_level(canvas, percent);
        else
            technical_geometry::battery_charge(canvas);
    }
    wchar_t number[8]{};
    swprintf_s(number, 8, L"%u%%", percent);
    GdiOwner<HFONT> font(create_font(dpi, osd_text_size));
    const UINT flags = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
    DrawContext c(dc, dpi, t);
    c.text({r.left + p(5), top + p(osd_main_top), r.right - p(5), top + p(osd_main_bottom)}, number,
           font.get(), t.text, flags);
    c.text({r.left + p(5), top + p(osd_secondary_top), r.right - p(5), top + p(osd_secondary_bottom)},
           name(source), font.get(), t.text, flags);
}
}
