#pragma once
#include "system_info.hpp"
#include <GDIPredator.hpp>

// Plain, always visible system card (586 x 222 DIP). No header button or chevron.
namespace hardware_card {
inline void paint(HDC dc, RECT bounds, unsigned dpi, const gdi_engine::Theme &t, HFONT font,
                  const system_info::Info &a) {
    using namespace gdi_engine;
    auto x = [&](int n) { return bounds.left + scale(n, dpi); };
    auto y = [&](int n) { return bounds.top + scale(n, dpi); };
    paint_rounded_frame(dc, bounds, scale(4, dpi), t.background, t.surface, t.border);
    DrawContext c(dc, dpi, t);
    auto text = [&](int left, int top, int width, int height, const std::wstring &value, COLORREF color,
                    UINT align = DT_LEFT) {
        c.text({x(left), y(top), x(left + width), y(top + height)}, value.c_str(), font, color,
               align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    auto glyph = [&](int left, int top, Glyph g) {
        draw(dc, x(left), y(top), scale(16, dpi), g, t.text, t.surface);
    };
    using system_info::known;

    glyph(16, 15, Glyph::System);
    text(28, 0, 546, 30, known(a.model), t.text);
    draw_predator(dc, x(25), y(55), scale(34, dpi), PredatorGlyph::PowerCpu, t.text, t.surface);
    text(50, 30, 520, 20, known(a.cpu), t.text);
    text(50, 50, 520, 20, known(a.topology), t.muted);
    text(50, 70, 290, 20, L"Caché L1 + L2 + L3: " + known(a.cache), t.text);
    text(345, 70, 226, 20, a.frequency.empty() ? L"Frecuencia: —" : a.frequency, t.text, DT_RIGHT);

    // One bar per core: P-Cores first, then E-Cores.
    if (a.p && a.e && a.cores && a.cores <= 64)
        for (unsigned i = 0; i < a.cores; ++i)
            fill(dc,
                 {x(50 + static_cast<int>(i * 520 / a.cores)), y(94),
                  x(50 + static_cast<int>((i + 1) * 520 / a.cores) - 3), y(104)},
                 i < a.p ? t.accent : thermal_curve_palette.system);

    auto cell = [&](int index, Glyph g, const wchar_t *title, const std::wstring &value) {
        const int left = index % 2 ? 299 : 8, top = 112 + 36 * (index / 2);
        glyph(left + 8, top + 17, g);
        text(left + 22, top, 258, 16, title, t.muted);
        text(left + 22, top + 16, 258, 16, value, t.text);
    };
    cell(0, Glyph::Memory, L"Memoria RAM", known(a.ram));
    cell(1, Glyph::Monitor, L"Pantalla", known(a.display));
    cell(2, Glyph::Report, L"BIOS / placa base",
         a.board.empty() ? known(a.bios) : known(a.bios) + L" · " + a.board);
    cell(3, Glyph::System, L"Sistema operativo", known(a.windows));
    cell(4, Glyph::Graphics, L"Gráficos 1", known(a.gpu1));
    cell(5, Glyph::Graphics, L"Gráficos 2", known(a.gpu2));
}
}
