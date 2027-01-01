#include "canvas.hpp"

namespace performance_popup {

void paint_history(Canvas &cv, int left, int top, int width, int height, const History &series, int maximum,
                  COLORREF color) {
    const RECT area{cv.x(left), cv.y(top), cv.x(left + width), cv.y(top + height)};
    const gdi_engine::ChartSeriesView view{series.values.data(), series.missing.data(), History::size, color};
    gdi_engine::sparkline(cv.dc, area, cv.dpi, view, 0, (std::max)(1, maximum));
}

namespace {
constexpr int card_top = 4, card_height = 170;

// Temperatura grande en la esquina de la tarjeta.
void big_temperature(Canvas &cv, int left, int width, const std::optional<unsigned> &value) {
    LOGFONTW shape{};
    if (!GetObjectW(cv.font, sizeof(shape), &shape))
        return;
    shape.lfHeight = -cv.px(20);
    shape.lfWeight = FW_SEMIBOLD;
    const HFONT large = CreateFontIndirectW(&shape);
    if (!large)
        return;
    const auto text = temperature(value);
    gdi_engine::DrawContext(cv.dc, cv.dpi, cv.t)
        .text({cv.x(left), cv.y(8), cv.x(left + width), cv.y(32)}, text.c_str(), large, cv.heat(value),
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(large);
}

// Anillo de uso con el porcentaje dentro y su historial al lado.
void usage(Canvas &cv, int left, const std::optional<unsigned> &value, const History &history, COLORREF color) {
    const unsigned used = value ? (std::min)(*value, 100u) : 0;
    const gdi_engine::ChartSlice slices[]{{double(used), color}, {double(100 - used), cv.t.border}};
    auto theme = cv.t;
    theme.background = cv.t.surface; // el anillo va sobre la tarjeta
    gdi_engine::circular_chart(cv.dc, {cv.x(left + 10), cv.y(32), cv.x(left + 74), cv.y(96)}, cv.dpi, theme,
                               slices, 2, true, .72);
    cv.text(left + 10, 56, 64, percent_text(value), cv.t.text, DT_CENTER);
    const int graph = cv.half - 92;
    gdi_engine::fill(cv.dc, {cv.x(left + 82), cv.y(90), cv.x(left + 82 + graph), cv.y(90) + 1}, cv.t.border);
    paint_history(cv, left + 82, 36, graph, 54, history, 100, color);
}
} // namespace

void paint_processor(Canvas &cv, const Snapshot &a, const Histories &h) {
    using namespace gdi_engine;
    const int half = cv.half;
    const auto colors = dark_ui::semantic_colors();
    cv.box(0, card_top, half, card_height);
    draw_predator(cv.dc, cv.x(16), cv.y(20), cv.px(20), PredatorGlyph::PowerCpu, colors.cpu.ink,
                  colors.cpu.paper);
    cv.text(30, 12, 60, L"CPU", colors.cpu.ink);
    big_temperature(cv, 70, half - 80, a.sensors.cpu_c);
    usage(cv, 0, a.cpu, h.cpu, colors.cpu.ink);
    const std::optional<std::uint64_t> used = a.ram_used, total = a.ram_total;
    cv.row(10, 100, half - 20, L"RAM", memory_text(used, total));
    cv.bar(10, 116, half - 20, a.ram_total ? static_cast<unsigned>(100 * a.ram_used / a.ram_total) : 0,
           colors.memory.ink);
    if (a.cores.empty())
        return;
    const auto count = static_cast<int>(a.cores.size()), efficient = count - static_cast<int>(a.p_cores);
    cv.row(10, 124, half - 20, std::to_wstring(a.p_cores) + (efficient ? L" P-Cores" : L" núcleos"),
           efficient ? std::to_wstring(efficient) + L" E-Cores" : L"");
    for (int i = 0; i < count; ++i) {
        const int left = 10 + i * (half - 20) / count;
        const int w = (std::max)(2, (half - 20) / count - 2);
        // Fondo y barra comparten la misma base para no salirse de la tarjeta.
        fill(cv.dc, {cv.x(left), cv.y(142), cv.x(left + w), cv.y(168)}, cv.t.border);
        fill(cv.dc, {cv.x(left), cv.y(168) - MulDiv(cv.px(26), a.cores[i], 100), cv.x(left + w), cv.y(168)},
             i < static_cast<int>(a.p_cores) ? colors.cpu.ink : colors.performance.ink);
    }
}

namespace {
constexpr int gpu_height = (card_height - 6) / 2; // dos tarjetas en el alto de la de CPU

// Tarjeta compacta: nombre y temperatura, uso con historial, memoria y motores.
void compact_gpu(Canvas &cv, int top, const wchar_t *name, bool sensor, const std::optional<unsigned> &celsius,
                 const std::optional<unsigned> &used, const History &history, const wchar_t *memory_label,
                 const std::optional<std::uint64_t> &memory, const std::optional<std::uint64_t> &capacity,
                 const std::wstring &engines) {
    using namespace gdi_engine;
    const int half = cv.half;
    const int left = half + 8;
    const auto colors = dark_ui::semantic_colors();
    cv.box(left, top, half, gpu_height);
    draw(cv.dc, cv.x(left + 16), cv.y(top + 13), cv.px(14), Glyph::Graphics, colors.gpu.ink, colors.gpu.paper);
    cv.text(left + 30, top + 5, 64, name, colors.gpu.ink);
    if (sensor) // La integrada no tiene sensor propio.
        cv.text(left + half - 70, top + 5, 60, temperature(celsius), cv.heat(celsius), DT_RIGHT);
    cv.text(left + 10, top + 24, 40, percent_text(used), cv.t.text);
    paint_history(cv, left + 54, top + 24, half - 64, 16, history, 100, colors.gpu.ink);
    cv.row(left + 10, top + 42, half - 20, memory_label, memory_text(memory, capacity));
    cv.bar(left + 10, top + 59, half - 20,
           memory && capacity ? gpu_telemetry::memory_percent(*memory, *capacity).value_or(0) : 0,
           colors.memory.ink);
    cv.text(left + 10, top + 65, half - 20, engines, cv.t.muted);
}

std::wstring engines_text(const std::optional<unsigned> &three_d, const std::optional<unsigned> &decode,
                          const std::optional<unsigned> &encode) {
    return L"3D " + percent_text(three_d) + L"  ·  Dec " + percent_text(decode) + L"  ·  Cod " +
           percent_text(encode);
}
} // namespace

void paint_graphics(Canvas &cv, const Snapshot &a, const Histories &h) {
    using namespace gdi_engine;
    if (a.gpu.integrated) { // Ambas a la vista.
        const auto &g = *a.gpu.integrated;
        compact_gpu(cv, card_top, L"GPU", true, a.sensors.gpu_c, a.gpu.utilization, h.gpu, L"VRAM", a.gpu.used,
                    a.gpu.total, engines_text(a.gpu.three_d, a.gpu.decode, a.gpu.encode));
        compact_gpu(cv, card_top + card_height - gpu_height, L"iGPU", false, std::nullopt, g.utilization, h.integrated,
                    L"Compartida", g.shared_used, g.shared_total, engines_text(g.three_d, g.decode, g.encode));
        return;
    }
    const int half = cv.half;
    const int right = half + 8;
    const auto colors = dark_ui::semantic_colors();
    cv.box(right, card_top, half, card_height);
    draw(cv.dc, cv.x(right + 16), cv.y(20), cv.px(16), Glyph::Graphics, colors.gpu.ink, colors.gpu.paper);
    cv.text(right + 30, 12, 64, L"GPU", colors.gpu.ink);
    big_temperature(cv, right + 130, half - 140, a.sensors.gpu_c);
    usage(cv, right, a.gpu.utilization, h.gpu, colors.gpu.ink);
    cv.row(right + 10, 100, half - 20, L"VRAM", memory_text(a.gpu.used, a.gpu.total));
    cv.bar(right + 10, 116, half - 20,
           a.gpu.used && a.gpu.total ? gpu_telemetry::memory_percent(*a.gpu.used, *a.gpu.total).value_or(0) : 0,
           colors.memory.ink);
    cv.row(right + 10, 124, half - 20, L"Compartida", memory_text(a.gpu.shared_used, a.gpu.shared_total));
    cv.row(right + 10, 140, half - 20, L"3D", percent_text(a.gpu.three_d));
    cv.row(right + 10, 156, half - 20, L"Decodif. / Codif.",
           percent_text(a.gpu.decode) + L" / " + percent_text(a.gpu.encode));
}
} // namespace performance_popup
