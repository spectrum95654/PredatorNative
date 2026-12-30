#include "canvas.hpp"

namespace performance_popup {

void paint_io(Canvas &cv, const Snapshot &a, const Histories &h) {
    using namespace gdi_engine;
    const int half = cv.half;
    const int right = half + 8;
    const auto colors = dark_ui::semantic_colors();
    // Dos líneas con la misma escala (mínimo 1 MB/s): la primera en color y la segunda atenuada.
    auto card = [&](int left, Glyph glyph, const wchar_t *title, const std::wstring &first,
                    const std::wstring &second, const History &one, const History &two) {
        cv.box(left, 316, half, 64);
        cv.head(left, 316, glyph, title);
        cv.text(left + 70, 322, half - 80, first + L"  ·  " + second, cv.t.text, DT_RIGHT);
        const int maximum = (std::max)({1000, one.peak(), two.peak()});
        paint_history(cv, left + 10, 344, half - 20, 28, two, maximum, cv.t.muted);
        paint_history(cv, left + 10, 344, half - 20, 28, one, maximum, colors.performance.ink);
    };
    card(0, Glyph::Ethernet, L"Red", L"↓ " + speed_text(a.received), L"↑ " + speed_text(a.sent), h.received,
         h.sent);
    card(right, Glyph::Drive, L"Disco", L"L " + speed_text(a.read), L"E " + speed_text(a.written), h.read,
         h.written);
}

void paint_footer(Canvas &cv, const Snapshot &a) {
    using namespace gdi_engine;
    const int half = cv.half;
    const int right = half + 8;
    draw(cv.dc, cv.x(16), cv.y(394), cv.px(16), Glyph::Temperature, cv.t.text, cv.t.surface);
    cv.text(30, 386, half - 30, L"Sistema " + temperature(a.sensors.auxiliary_c), cv.t.muted);
    const auto minutes = GetTickCount64() / 60000;
    const auto uptime =
        minutes >= 1440
            ? std::to_wstring(minutes / 1440) + L" d " + std::to_wstring(minutes / 60 % 24) + L" h"
            : std::to_wstring(minutes / 60) + L" h " + std::to_wstring(minutes % 60) + L" min";
    cv.text(right, 386, half - 4, L"Encendido " + uptime, cv.t.muted, DT_RIGHT);
}
} // namespace performance_popup
