#include "../../performance_popup.hpp"

namespace performance_popup {

void Panel::request() {
    if (!active || worker.joinable())
        return;
    const HWND target = window;
    try {
        worker = predator::wmi::post(predator::wmi::TaskQueue::Telemetry, [this, target] {
            try {
                next = collector.read(active);
            } catch (...) {
                next = {};
            }
            PostMessageW(target, sample_message, 0, 0);
        });
    } catch (...) {}
}

bool Panel::init(HWND h, RECT area, unsigned dpi, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    s.window = h;
    // Icono junto al título de la tarjeta de GPU; visible solo si hay integrada.
    gdi_engine::ActionPresentation look;
    look.custom_glyph = gdi_engine::Glyph::Refresh;
    look.show_text = false;
    look.layout.icon_size = 14;
    look.layout.padding = 3;
    s.swap = gdi_engine::create_action_button(h, swap_id, L"Ver GPU integrada", look);
    if (s.swap) {
        const int half = (MulDiv(area.right - area.left, 96, static_cast<int>(dpi)) - 8) / 2;
        gdi_engine::set_action_presentation(s.swap, look);
        gdi_engine::set_gdi_engine_tooltip(s.swap, L"Ver GPU integrada");
        gdi_engine::place(s.swap, area.left + gdi_engine::scale(half + 8 + 96, dpi),
                          area.top + gdi_engine::scale(8, dpi), gdi_engine::scale(28, dpi),
                          gdi_engine::scale(24, dpi));
        ShowWindow(s.swap, SW_HIDE);
    }
    s.active = true;
    s.request();
    // Rates need two samples: the second one comes early.
    return SetTimer(h, timer, 1000, nullptr) != 0;
}

void Panel::destroy(HWND h, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    s.active = false;
    KillTimer(h, timer);
    s.worker.join();
}

bool Panel::message(HWND h, UINT m, WPARAM w, LPARAM, LRESULT &out, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    if (m == WM_TIMER && w == timer) {
        SetTimer(h, timer, 2000, nullptr);
        s.request();
    } else if (m == sample_message && s.active) {
        s.worker.join();
        s.shot = std::move(s.next);
        s.history.push(s.shot);
        if (s.swap)
            ShowWindow(s.swap, s.shot.gpu.integrated ? SW_SHOW : SW_HIDE);
        InvalidateRect(h, nullptr, FALSE);
    } else if (m == WM_COMMAND && LOWORD(w) == swap_id && HIWORD(w) == BN_CLICKED) {
        s.integrated = !s.integrated;
        const auto tip = s.integrated ? L"Ver GPU NVIDIA" : L"Ver GPU integrada";
        SetWindowTextW(s.swap, tip);
        gdi_engine::set_gdi_engine_tooltip(s.swap, tip);
        InvalidateRect(h, nullptr, FALSE);
    } else
        return false;
    out = 0;
    return true;
}

std::wstring Panel::format(const wchar_t *pattern, double value) {
    wchar_t text[48]{};
    swprintf_s(text, pattern, value);
    return text;
}

void show(HWND anchor, HFONT font) {
    Panel panel{font};
    gdi_engine::PopupPanelConfig config;
    config.title = L"Rendimiento";
    config.width = 580;
    config.height = 392; // Contenido más el margen del panel
    config.right_align = false;
    config.prefer_above = true;
    config.context = &panel;
    config.initialize = Panel::init;
    config.destroy = Panel::destroy;
    config.paint = Panel::paint;
    config.message = Panel::message;
    gdi_engine::show_popup_panel(anchor, config);
}
} // namespace performance_popup
