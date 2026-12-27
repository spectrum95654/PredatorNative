#include "canvas.hpp"

namespace performance_popup {

void paint_processor(Canvas &cv, const Snapshot &a) {
    using namespace gdi_engine;
    const int half = cv.half;
    // CPU
    cv.box(0, 26, half, 164);
    draw_predator(cv.dc, cv.x(16), cv.y(40), cv.px(20), PredatorGlyph::PowerCpu, cv.t.text, cv.t.surface);
    cv.text(30, 32, 100, L"CPU", cv.t.text);
    cv.text(10, 32, half - 20, temperature(a.sensors.cpu_c), cv.heat(a.sensors.cpu_c), DT_RIGHT);
    cv.row(10, 54, half - 20, L"Uso", percent_text(a.cpu));
    cv.bar(10, 72, half - 20, a.cpu.value_or(0));
    const std::optional<std::uint64_t> used = a.ram_used, total = a.ram_total;
    cv.row(10, 80, half - 20, L"RAM", memory_text(used, total));
    cv.bar(10, 98, half - 20, a.ram_total ? static_cast<unsigned>(100 * a.ram_used / a.ram_total) : 0);
    if (!a.cores.empty()) {
        const auto count = static_cast<int>(a.cores.size()), efficient = count - static_cast<int>(a.p_cores);
        cv.row(10, 108, half - 20, std::to_wstring(a.p_cores) + (efficient ? L" P-Cores" : L" núcleos"),
               efficient ? std::to_wstring(efficient) + L" E-Cores" : L"");
        for (int i = 0; i < count; ++i) {
            const int left = 10 + i * (half - 20) / count;
            const int w = (std::max)(2, (half - 20) / count - 2);
            fill(cv.dc, {cv.x(left), cv.y(128), cv.x(left + w), cv.y(178)}, cv.t.border);
            fill(cv.dc,
                 {cv.x(left), cv.y(178) - MulDiv(cv.px(50), a.cores[i], 100), cv.x(left + w), cv.y(178)},
                 i < static_cast<int>(a.p_cores) ? cv.t.accent : cv.t.muted);
        }
    }
}

void paint_graphics(Canvas &cv, const Snapshot &a) {
    using namespace gdi_engine;
    const int half = cv.half;
    const int right = half + 8;
    // GPU
    cv.box(right, 26, half, 164);
    cv.head(right, 26, Glyph::Graphics, L"GPU");
    cv.text(right + 10, 32, half - 20, temperature(a.sensors.gpu_c), cv.heat(a.sensors.gpu_c), DT_RIGHT);
    cv.row(right + 10, 54, half - 20, L"Uso", percent_text(a.gpu.utilization));
    cv.bar(right + 10, 72, half - 20, a.gpu.utilization.value_or(0));
    cv.row(right + 10, 80, half - 20, L"VRAM", memory_text(a.gpu.used, a.gpu.total));
    cv.bar(right + 10, 98, half - 20,
           a.gpu.used && a.gpu.total ? gpu_telemetry::memory_percent(*a.gpu.used, *a.gpu.total).value_or(0)
                                     : 0);
    cv.row(right + 10, 108, half - 20, L"Compartida", memory_text(a.gpu.shared_used, a.gpu.shared_total));
    cv.row(right + 10, 126, half - 20, L"3D", percent_text(a.gpu.three_d));
    cv.row(right + 10, 144, half - 20, L"Decodificación", percent_text(a.gpu.decode));
    cv.row(right + 10, 162, half - 20, L"Codificación", percent_text(a.gpu.encode));
}
} // namespace performance_popup
