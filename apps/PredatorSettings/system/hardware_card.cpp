#include "hardware_card.hpp"

namespace hardware_card {

// DIP
void paint(HDC dc, RECT bounds, unsigned dpi, const gdi_engine::Theme &t, HFONT font,
                  const system_info::Info &a) {
    using namespace gdi_engine;
    using system_info::known;
    const auto colors = hardware_palette(t, t.background != RGB(255, 255, 255));
    auto x = [&](int n) { return bounds.left + scale(n, dpi); };
    auto y = [&](int n) { return bounds.top + scale(n, dpi); };
    fill(dc, bounds, t.background);
    DrawContext c(dc, dpi, t);
    auto box = [&](int left, int top, int w, int h) {
        paint_rounded_frame(dc, {x(left), y(top), x(left + w), y(top + h)}, scale(4, dpi), t.background,
                            t.surface, t.border);
    };
    auto text = [&](int left, int top, int w, const std::wstring &value, COLORREF color, UINT align = DT_LEFT) {
        if (!value.empty())
            c.text({x(left), y(top), x(left + w), y(top + 16)}, value.c_str(), font, color,
                   align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    auto glyph = [&](int cx, int cy, Glyph g, COLORREF ink) {
        draw(dc, x(cx), y(cy), scale(16, dpi), g, ink, t.surface);
    };
    auto title = [&](int left, int top, const wchar_t *name, COLORREF ink) {
        text(left + 34, top + 7, 249, name, ink);
    };
    // Icon, muted label, value and up to two muted detail lines.
    auto item = [&](int left, int top, Glyph g, const std::wstring &label, const std::wstring &value,
                    const std::wstring &first, const std::wstring &second, COLORREF accent) {
        glyph(left + 18, top + 15, g, accent);
        text(left + 34, top, 249, label, t.muted);
        text(left + 34, top + 15, 249, value, t.text);
        text(left + 34, top + 30, 249, first, t.muted);
        text(left + 34, top + 45, 249, second, t.muted);
    };

    box(0, 0, width, 92);
    draw_predator(dc, x(18), y(15), scale(22, dpi), PredatorGlyph::PowerCpu, colors.cpu.ink, colors.cpu.paper);
    title(0, 0, L"Procesador", colors.cpu.ink);
    text(34, 28, 540, known(a.cpu), t.text);
    text(34, 46, 280, known(a.topology), t.muted);
    std::wstring clock = a.cache.empty() ? L"" : L"Caché " + a.cache;
    if (!a.frequency.empty())
        clock += (clock.empty() ? L"" : L" · ") + a.frequency;
    text(314, 46, 260, clock, t.muted, DT_RIGHT);
    // One bar per core: P-Cores first, then E-Cores.
    if (a.p && a.e && a.cores && a.cores <= 64)
        for (unsigned i = 0; i < a.cores; ++i)
            fill(dc,
                 {x(34 + static_cast<int>(i * 540 / a.cores)), y(72),
                  x(34 + static_cast<int>((i + 1) * 540 / a.cores) - 3), y(82)},
                 i < a.p ? colors.cpu.ink : colors.performance.ink);

    box(0, 100, 289, 176);
    draw_predator(dc, x(18), y(115), scale(22, dpi), PredatorGlyph::ExtraEmblem, colors.system.ink,
                  colors.system.paper);
    title(0, 100, L"Equipo", colors.system.ink);
    text(34, 128, 249, known(a.model), t.text);
    item(0, 146, Glyph::Report, L"BIOS / placa base",
         a.bios_date.empty() ? known(a.bios) : known(a.bios) + L" · " + a.bios_date, a.board, L"",
         colors.system.ink);
    item(0, 196, Glyph::Grid, L"Sistema operativo", known(a.windows), L"", L"", colors.system.ink);
    item(0, 232, Glyph::Tag, L"Número de serie", known(a.serial), L"", L"", colors.system.ink);

    box(297, 100, 289, 176);
    glyph(315, 115, Glyph::Database, colors.memory.ink);
    title(297, 100, L"Memoria y almacenamiento", colors.memory.ink);
    item(297, 130, Glyph::Memory, L"RAM", known(a.ram), a.slots, L"", colors.memory.ink);
    // Modules side by side; one that does not fit moves to the next row (two rows at most).
    std::vector<std::wstring> rows;
    const HGDIOBJ previous = SelectObject(dc, font);
    for (const auto &module : a.ram_modules) {
        const std::wstring joined = rows.empty() ? module : rows.back() + L"   " + module;
        SIZE size{};
        GetTextExtentPoint32W(dc, joined.c_str(), static_cast<int>(joined.size()), &size);
        if (!rows.empty() && (size.cx <= scale(249, dpi) || rows.size() == 2))
            rows.back() = joined;
        else
            rows.push_back(module);
    }
    SelectObject(dc, previous);
    const int count = static_cast<int>(rows.size());
    for (int i = 0; i < count; ++i)
        text(331, 175 + i * 15, 249, rows[i], t.muted);
    item(297, count ? 181 + count * 15 : 188, Glyph::SSD, a.disk_kind.empty() ? L"Disco" : a.disk_kind,\n         known(a.disk1),
         a.disk2.empty() ? a.free : a.disk2, a.disk2.empty() ? std::wstring{} : a.free, colors.storage.ink);

    box(0, 284, 289, 140);
    glyph(18, 299, Glyph::Graphics, colors.gpu.ink);
    title(0, 284, L"Gráficos", colors.gpu.ink);
    item(0, 314, Glyph::Graphics, L"Gráficos 1", known(a.gpu1), a.gpu1_detail, L"", colors.gpu.ink);
    item(0, 366, Glyph::Graphics, L"Gráficos 2", known(a.gpu2), a.gpu2_detail, L"", colors.gpu.ink);

    box(297, 284, 289, 140);
    glyph(315, 299, Glyph::Monitor, colors.system.ink);
    title(297, 284, L"Pantalla", colors.system.ink);
    item(297, 314, Glyph::Maximize, L"Resolución", known(a.display), L"", L"", colors.system.ink);
    item(297, 350, Glyph::Image, L"Panel", known(a.panel), L"", L"", colors.system.ink);
    item(297, 386, Glyph::Palette, L"HDR", known(a.hdr), L"", L"", colors.system.ink);
}
}
