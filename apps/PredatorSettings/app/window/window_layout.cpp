// Tamaño, desplazamiento, cabecera, foco y avisos de batería.
#include "app/app.hpp"

namespace app {
// System is a child panel: keep the common header fixed and scroll only it.
void scroll_system(HWND h, int pos) {
    if (!ui.hardware_page)
        return;
    ui.system_scroll = settings::layout::clamp_scroll(pos, ui.system_content, ui.system_viewport);
    if (auto panel = settings_panel::window())
        SetWindowPos(panel, nullptr, 0, px(settings::layout::panel_top) - ui.system_scroll, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    SCROLLINFO info{sizeof(info), SIF_POS};
    info.nPos = ui.system_scroll;
    SetScrollInfo(h, SB_VERT, &info, TRUE);
    // Prevent the panel from painting over the fixed module navigation (child clipping).
    if (auto panel = settings_panel::window()) {
        HRGN previous = CreateRectRgn(0, 0, 0, 0);
        const bool clipped = previous && GetWindowRgn(panel, previous) != ERROR;
        if (!ui.system_scroll) {
            if (clipped)
                SetWindowRgn(panel, nullptr, TRUE);
        } else {
            RECT r{};
            GetClientRect(panel, &r);
            auto region = CreateRectRgn(0, ui.system_scroll, r.right, r.bottom);
            if (region) {
                if (clipped && EqualRgn(previous, region))
                    DeleteObject(region);
                else if (!SetWindowRgn(panel, region, TRUE))
                    DeleteObject(region);
            }
        }
        if (previous)
            DeleteObject(previous);
    }
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void fit_window(HWND h) {
    if (ui.fitting || IsIconic(h))
        return;

    struct Guard {
        bool &b;

        Guard(bool &v) : b(v) {
            b = true;
        }

        ~Guard() {
            b = false;
        }
    } guard(ui.fitting);

    const int desired =
        px(ui.controls_page   ? settings::layout::panel_top + ui.controls.height()
           : ui.cpu_page      ? settings::layout::panel_top + cpu_energy::Panel::height
           : ui.hotkeys_page  ? settings::layout::panel_top + ui.hotkeys.height() + 7
           : ui.cooling_page  ? settings::layout::panel_top + ui.cooling.height()
           : ui.hardware_page ? settings::layout::system_height(settings_panel::battery_expanded(),
                                                                settings_panel::sections_extra_height())
                              : settings::layout::rgb_height);
    RECT client{}, window{};
    if (!GetClientRect(h, &client) || !GetWindowRect(h, &window))
        return;
    const int nonclient = window.bottom - window.top - (client.bottom - client.top);
    int height = desired, top = window.top, left = window.left;
    MONITORINFO monitor{sizeof(MONITORINFO)};
    if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &monitor)) {
        // RECT uses LONG on Win32; the layout model uses int coordinates.
        const int work_top = static_cast<int>(monitor.rcWork.top);
        const int work_bottom = static_cast<int>(monitor.rcWork.bottom);
        height = (std::min)(height, (std::max)(1, work_bottom - work_top - nonclient -
                                                      2 * px(settings::layout::edge_margin)));
        top = settings::layout::anchored_edge(work_top, work_bottom, height + nonclient,
                                              px(settings::layout::edge_margin));
    }
    const bool scroll = ui.hardware_page && desired > height;
    ui.system_content = ui.hardware_page ? desired - px(settings::layout::panel_top) : 0;
    ui.system_viewport = ui.hardware_page ? height - px(settings::layout::panel_top) : 0;
    ShowScrollBar(h, SB_VERT, scroll);
    if (!scroll)
        ui.system_scroll = 0;
    SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS};
    info.nMin = 0;
    info.nMax = (std::max)(0, ui.system_content - 1);
    info.nPage = static_cast<UINT>((std::max)(0, ui.system_viewport));
    info.nPos = settings::layout::clamp_scroll(ui.system_scroll, ui.system_content, ui.system_viewport);
    if (scroll)
        SetScrollInfo(h, SB_VERT, &info, TRUE);
    GetClientRect(h, &client);
    GetWindowRect(h, &window);
    const int width =
        px(settings::layout::width) + (window.right - window.left) - (client.right - client.left);
    if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &monitor))
        left = settings::layout::anchored_edge(static_cast<int>(monitor.rcWork.left),
                                               static_cast<int>(monitor.rcWork.right), width,
                                               px(settings::layout::edge_margin));
    if (client.bottom != height || client.right != px(settings::layout::width) || window.top != top ||
        window.left != left)
        SetWindowPos(h, HWND_TOPMOST, left, top, width, height + nonclient, SWP_NOACTIVATE);
    if (ui.hardware_page)
        scroll_system(h, info.nPos);
    if (ui.cooling_page) {
        RECT actual{};
        GetClientRect(h, &actual);
        ui.cooling.resize_viewport(actual.bottom - px(settings::layout::panel_top), actual.right);
        if (ui.thermal && ui.thermal_page)
            ui.thermal->resize_viewport(
                actual.bottom - px(settings::layout::panel_top + cooling_panel::Panel::mode_height),
                actual.right);
    }
}

bool close_on_focus_loss() {
    return ui.activation_armed && ui.ready && !ui.close_pending && !ui.modal_dialog &&
           !ui.cooling.history.menu_open &&
           cooling::dismiss_on_blur(ui.cooling_page, ui.cooling.history.close_on_blur);
}

void queue_visible_refresh(HWND h) {
    if (!ui.visible_refresh_pending)
        ui.visible_refresh_pending = PostMessageW(h, refresh_visible_message, 0, 0) != FALSE;
}

void queue_focus_close(HWND h) {
    if (close_on_focus_loss() && !ui.focus_close_pending)
        ui.focus_close_pending = PostMessageW(h, focus_close_message, 0, 0) != FALSE;
}

void refresh_header_clock(HWND h) {
    KillTimer(h, HEADER_CLOCK_TICK);
    if (!IsWindowVisible(h) || IsIconic(h))
        return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t text[6] = {wchar_t(L'0' + t.wHour / 10),   wchar_t(L'0' + t.wHour % 10),   L':',
                       wchar_t(L'0' + t.wMinute / 10), wchar_t(L'0' + t.wMinute % 10), 0};
    ui.header.set_right_text(text, 48);
    SetTimer(h, HEADER_CLOCK_TICK, 60000u - t.wSecond * 1000u - t.wMilliseconds, nullptr);
}

bool battery_visible() noexcept {
    return ui.ready && !ui.close_pending && ui.hardware_page && !IsIconic(GetParent(ui.modules[0])) &&
           settings_panel::battery_expanded();
}

void stop_battery_events(HWND h) {
    KillTimer(h, BATTERY_DEBOUNCE);
    if (ui.source_notify) {
        UnregisterPowerSettingNotification(ui.source_notify);
        ui.source_notify = nullptr;
    }
    if (ui.percent_notify) {
        UnregisterPowerSettingNotification(ui.percent_notify);
        ui.percent_notify = nullptr;
    }
}

void sync_battery_events(HWND h) {
    if (!battery_visible()) {
        stop_battery_events(h);
        return;
    }
    if (!ui.source_notify)
        ui.source_notify = RegisterPowerSettingNotification(h, &acdc_source, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (!ui.percent_notify)
        ui.percent_notify =
            RegisterPowerSettingNotification(h, &battery_percent, DEVICE_NOTIFY_WINDOW_HANDLE);
}
} // namespace app
