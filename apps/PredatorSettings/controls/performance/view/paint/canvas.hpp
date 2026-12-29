#pragma once
// Drawing helpers shared by the sections of the "Rendimiento" window. Coordinates are in DIP.
#include "../../performance_popup.hpp"

namespace performance_popup {
struct Canvas {
    HDC dc;
    RECT r;
    unsigned dpi;
    const gdi_engine::Theme &t;
    HFONT font;
    gdi_engine::DrawContext c;
    int width, half;

    Canvas(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, HFONT font);
    int px(int n) const;
    int x(int n) const;
    int y(int n) const;
    void text(int left, int top, int w, const std::wstring &value, COLORREF color, UINT align = DT_LEFT);
    void row(int left, int top, int w, const std::wstring &label, const std::wstring &value);
    void bar(int left, int top, int w, unsigned percent, COLORREF color = CLR_INVALID);
    void box(int left, int top, int w, int h);
    void head(int left, int top, gdi_engine::Glyph g, const wchar_t *name);
    COLORREF heat(const std::optional<unsigned> &value) const;
};

std::wstring temperature(const std::optional<unsigned> &value);
std::wstring percent_text(const std::optional<unsigned> &value);
std::wstring memory_text(const std::optional<std::uint64_t> &used, const std::optional<std::uint64_t> &total);
std::wstring speed_text(const std::optional<std::uint64_t> &value);

void paint_processor(Canvas &cv, const Snapshot &a);
void paint_graphics(Canvas &cv, const Snapshot &a);
void paint_processes(Canvas &cv, const Snapshot &a);
void paint_io(Canvas &cv, const Snapshot &a);
void paint_footer(Canvas &cv, const Snapshot &a);
} // namespace performance_popup
