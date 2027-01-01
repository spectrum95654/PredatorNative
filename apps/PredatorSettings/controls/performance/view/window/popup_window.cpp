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

bool Panel::init(HWND h, RECT, unsigned, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    s.window = h;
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
