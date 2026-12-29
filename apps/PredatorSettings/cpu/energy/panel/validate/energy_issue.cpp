#include "../../../cpu_energy.hpp"

namespace cpu_energy {
namespace {
const wchar_t *column(unsigned i) {
    constexpr const wchar_t *names[] = {L"E-Core CA", L"P-Core CA", L"E-Core Batería", L"P-Core Batería"};
    return names[i % 4];
}
} // namespace

// Text for the first wrong field; also updates the cells to be marked.
std::wstring Panel::field_error() {
    issue.reset();
    if (!ready || !custom())
        return {};
    for (unsigned i = 0; i < 20; ++i) {
        if (cpu_presets::dynamic(i))
            continue;
        wchar_t b[16]{};
        GetWindowTextW(fields[i], b, 16);
        if (!cpu_power_model::percent_text(b)) {
            issue = cpu_presets::Issue{i, i};
            return std::wstring(column(i)) + L": escribe un valor entre 0 y 100.";
        }
    }
    const auto v = displayed();
    issue = cpu_presets::find_issue(v);
    if (!issue)
        return {};
    const std::wstring name = column(issue->low);
    if (issue->low == issue->high)
        return name + L": el estado máximo no puede ser 0.";
    const wchar_t *what = issue->low < 4 ? L": el estado mínimo (" : L": el mínimo de núcleos (";
    return name + what + std::to_wstring(v[issue->low]) + L") es mayor que el máximo (" +
           std::to_wstring(v[issue->high]) + L").";
}

void Panel::validate() {
    const auto text = field_error();
    SetWindowTextW(error_label, text.c_str());
    InvalidateRect(panel, nullptr, FALSE);
}

// Red frame around the wrong cells and a line under the power source in use.
void Panel::paint_marks(HDC dc) {
    auto frame = [&](RECT r, COLORREF color) {
        auto brush = CreateSolidBrush(color);
        if (!brush)
            return;
        FillRect(dc, &r, brush);
        DeleteObject(brush);
    };
    if (issue)
        for (unsigned i : {issue->low, issue->high}) {
            auto r = field_bounds[i];
            InflateRect(&r, px(2), px(2));
            const int t = px(2);
            frame({r.left, r.top, r.right, r.top + t}, RGB(226, 75, 74));
            frame({r.left, r.bottom - t, r.right, r.bottom}, RGB(226, 75, 74));
            frame({r.left, r.top, r.left + t, r.bottom}, RGB(226, 75, 74));
            frame({r.right - t, r.top, r.right, r.bottom}, RGB(226, 75, 74));
        }
    if (power_source >= 0) {
        RECT r{};
        GetWindowRect(source_labels[power_source], &r);
        MapWindowPoints(HWND_DESKTOP, panel, reinterpret_cast<POINT *>(&r), 2);
        const auto t = gdi_engine::theme_for_window(panel);
        frame({r.left, r.bottom + px(1), r.right, r.bottom + px(3)}, t.accent);
    }
}
} // namespace cpu_energy
