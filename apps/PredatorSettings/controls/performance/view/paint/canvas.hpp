#pragma once
// Domain-specific performance layout and thermal presentation.
// Generic drawing primitives are provided by GDIEngine's PaintCanvas.
#include "../../performance_popup.hpp"
#include <GDICanvas.hpp>

namespace performance_popup {
struct Canvas : gdi_engine::PaintCanvas {
    int width, half;

    Canvas(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, HFONT font);
    COLORREF heat(const std::optional<unsigned> &value) const;
};

std::wstring temperature(const std::optional<unsigned> &value);
std::wstring percent_text(const std::optional<unsigned> &value);
std::wstring memory_text(const std::optional<std::uint64_t> &used, const std::optional<std::uint64_t> &total);
std::wstring speed_text(const std::optional<std::uint64_t> &value);

// Mini gráfica de historial en coordenadas DIP.
void paint_history(Canvas &cv, int left, int top, int width, int height, const History &history, int maximum,
                   COLORREF color);

void paint_processor(Canvas &cv, const Snapshot &a, const Histories &history);
void paint_graphics(Canvas &cv, const Snapshot &a, const Histories &history, bool integrated);
void paint_processes(Canvas &cv, const Snapshot &a);
void paint_io(Canvas &cv, const Snapshot &a, const Histories &history);
void paint_footer(Canvas &cv, const Snapshot &a);
} // namespace performance_popup
