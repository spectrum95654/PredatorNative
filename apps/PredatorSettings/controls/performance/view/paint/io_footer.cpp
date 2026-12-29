#include "canvas.hpp"

namespace performance_popup {

void paint_io(Canvas &cv, const Snapshot &a) {
    using namespace gdi_engine;
    const int half = cv.half;
    const int right = half + 8;
    // Network and disk
    cv.box(0, 278, half, 62);
    cv.head(0, 278, Glyph::Ethernet, L"Red");
    cv.row(10, 302, half - 20, L"Bajada", speed_text(a.received));
    cv.row(10, 318, half - 20, L"Subida", speed_text(a.sent));
    cv.box(right, 278, half, 62);
    cv.head(right, 278, Glyph::Drive, L"Disco");
    cv.row(right + 10, 302, half - 20, L"Lectura", speed_text(a.read));
    cv.row(right + 10, 318, half - 20, L"Escritura", speed_text(a.written));
}

void paint_footer(Canvas &cv, const Snapshot &a) {
    using namespace gdi_engine;
    const int half = cv.half;
    const int right = half + 8;
    // Footer
    draw(cv.dc, cv.x(16), cv.y(354), cv.px(16), Glyph::Temperature, cv.t.text, cv.t.surface);
    cv.text(30, 346, half - 30, L"Sistema " + temperature(a.sensors.auxiliary_c), cv.t.muted);
    const auto minutes = GetTickCount64() / 60000;
    const auto uptime =
        minutes >= 1440
            ? std::to_wstring(minutes / 1440) + L" d " + std::to_wstring(minutes / 60 % 24) + L" h"
            : std::to_wstring(minutes / 60) + L" h " + std::to_wstring(minutes % 60) + L" min";
    cv.text(right, 346, half - 4, L"Encendido " + uptime, cv.t.muted, DT_RIGHT);
}
} // namespace performance_popup
