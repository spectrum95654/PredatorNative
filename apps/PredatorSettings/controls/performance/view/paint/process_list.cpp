#include "canvas.hpp"

namespace performance_popup {

void paint_processes(Canvas &cv, const Snapshot &a) {
    using namespace gdi_engine;
    const int half = cv.half;
    const int right = half + 8;
    const int width = cv.width;
    // Processes
    cv.box(0, 204, width, 104);
    cv.head(0, 204, Glyph::Gauge, L"Procesos que más consumen");
    const int column = half - 20;
    cv.text(10, 226, column, L"Más CPU", cv.t.muted);
    cv.text(right + 10, 226, column, L"Más RAM", cv.t.muted);
    for (size_t i = 0; i < a.top_cpu.size() && i < 4; ++i) {
        const int top = 242 + static_cast<int>(i) * 15;
        cv.text(10, top, column - 60, a.top_cpu[i].name, cv.t.text);
        cv.text(10 + column - 56, top, 56, Panel::format(L"%.0f %%", a.top_cpu[i].cpu), cv.t.text, DT_RIGHT);
    }
    for (size_t i = 0; i < a.top_ram.size() && i < 4; ++i) {
        const int top = 242 + static_cast<int>(i) * 15;
        const double bytes = double(a.top_ram[i].ram);
        cv.text(right + 10, top, column - 70, a.top_ram[i].name, cv.t.text);
        cv.text(right + 10 + column - 66, top, 66,
                bytes >= 1073741824.0 ? Panel::format(L"%.1f GB", bytes / 1073741824.0)
                                      : Panel::format(L"%.0f MB", bytes / 1048576.0),
                cv.t.text, DT_RIGHT);
    }
    if (a.top_cpu.empty())
        cv.text(10, 242, column, L"Midiendo…", cv.t.muted);
}
} // namespace performance_popup
