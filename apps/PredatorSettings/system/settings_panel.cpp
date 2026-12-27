#include "system/settings_panel/internal.hpp"

namespace settings_panel {
namespace detail {
int px(int n) {
    return MulDiv(n, ui.dpi, 96);
}
}
using namespace detail;


HWND create(HWND parent, HFONT font, HFONT heading, HFONT help, int dpi) {
    ui.font = font;
    ui.heading = heading;
    ui.help = help;
    ui.dpi = dpi;
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"PredatorSettings.HardwarePanel";
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Cannot register hardware panel");
    ui.ready = false;
    ui.closing = false;
    ui.panel = CreateWindowExW(
        WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0,
        px(settings::layout::panel_top), px(settings::layout::width),
        px(settings::layout::panel_height(false) + extra_height()), parent, nullptr, wc.hInstance, nullptr);
    if (!ui.panel)
        throw std::runtime_error("Cannot create hardware panel");
    return ui.panel;
}

void show(bool active) {
    if (!ui.panel)
        return;
    const bool entering = active && !ui.active;
    ui.active = active;
    ui.read_initial.store(active, std::memory_order_release);
    if (!active) {
        ui.cal_confirm = 0;
        ui.refresh.cancel();
        ui.display_pending = false;
    } else if (entering) {
        if (ui.initial_started && ui.shown.initial_complete)
            ui.display_pending = true;
        if (ui.expanded)
            ui.refresh.request(true);
    }
    ShowWindow(ui.panel, active ? SW_SHOW : SW_HIDE);
    enable_controls();
    maybe_read();
}

void set_available(bool available) {
    if (!ui.panel)
        return;
    const bool changed = ui.available != available;
    ui.available = available;
    if (changed && ui.active)
        enable_controls();
    if (ui.active)
        maybe_read();
}

void refresh_battery() {
    if (!ui.panel || ui.closing || !ui.active || !ui.expanded)
        return;
    ui.refresh.request(true);
    maybe_read();
}

HWND window() noexcept {
    return ui.panel;
}

bool battery_expanded() noexcept {
    return ui.expanded;
}

int sections_extra_height() noexcept {
    return extra_height();
}

bool busy() noexcept {
    return ui.busy();
}

HANDLE worker_handle() noexcept {
    return ui.busy() ? ui.worker.native_handle() : nullptr;
}

void finish() {
    if (ui.busy())
        finish_impl();
}

void begin_close() {
    ui.closing = true;
    ui.read_initial.store(false, std::memory_order_release);
    ui.refresh.cancel();
    if (ui.panel)
        enable_controls();
}

void cancel_close() {
    ui.closing = false;
    ui.read_initial.store(ui.active, std::memory_order_release);
    if (ui.panel) {
        enable_controls();
        if (ui.active && ui.expanded)
            ui.refresh.request(true);
    }
}

void join() {
    if (ui.worker.joinable())
        ui.worker.join();
}
}
