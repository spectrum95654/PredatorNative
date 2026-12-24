#include "../common/ipc_names.hpp"
#include "predator_version.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(                                                                                             \
    linker,                                                                                                  \
    "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <array>
#include <algorithm>
#include <atomic>
#include <cwchar>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>
#include <thread>
#include <optional>
#include <memory>
#include <utility>
#include "rgb_preferences.hpp"
#include "rgb_queue.hpp"
#include "restore_plan.hpp"
#include "ui_status.hpp"
#include "preferences_store.hpp"
#include "settings_panel.hpp"
#include "cpu_energy.hpp"
#include <commdlg.h>
#include "settings_model.hpp"
#include "dark_ui.hpp"
#include "windows_theme.hpp"
#include <GDIWindow.hpp>
#include <GDIDialog.hpp>
#include <GDIColorPicker.hpp>
#include "cooling_panel.hpp"
#include "thermal_panel.hpp"
#include "hotkeys_host.hpp"
#include "hotkeys_panel.hpp"
#include "controls_panel.hpp"
#include "credits_panel.hpp"
#include <GDIToast.hpp>
#include <GDIList.hpp>
#include <GDIWidgets.hpp>
#include "predator/activation.hpp"
#include "predator/lighting.hpp"
#include "predator/keyboard.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
using namespace predator;

namespace {
constexpr int TIMER_SWITCH = settings_panel::timer_switch_id, DEVICES = 102;
constexpr UINT_PTR RGB_DEBOUNCE = 1, BATTERY_DEBOUNCE = 2, COOLING_TICK = 3, BRIGHTNESS_TICK = 23,
                   HEADER_NOTICE_TICK = 24, HEADER_CLOCK_TICK = 25;
constexpr int MODULE = 800;
constexpr UINT refresh_visible_message = WM_APP + 30, focus_close_message = WM_APP + 31;
// Power source and remaining-charge notifications, using documented Windows GUIDs.
constexpr GUID acdc_source = {0x5d3e9a59, 0xe9D5, 0x4b00, {0xa6, 0xbd, 0xff, 0x34, 0xff, 0x51, 0x65, 0x48}};
constexpr GUID battery_percent = {
    0xa7ad8041, 0xb45a, 0x4cae, {0x87, 0xa3, 0xee, 0xcb, 0xb4, 0x68, 0xa9, 0xe1}};
constexpr int PICK_ZONE = 310, PICK_AUX = 320, RGB_POWER = 330, RGB_PREVIEW = 331;
constexpr auto &effects = rgb::effects;
constexpr const wchar_t *effect_names[] = {L"Directo", L"Estático", L"Respiración",
                                           L"Neón",    L"Onda",     L"Desplazamiento",
                                           L"Zoom",    L"Meteoro",  L"Destellos"};

struct Row {
    HWND effect{}, brightness{}, speed{}, direction{}, color{}, picker{}, brightness_value{}, speed_value{};
    int last_brightness = 0, last_speed = 1;
    LedEffect mode = LedEffect::Direct;
};

struct Ui {
    Row keyboard{};
    std::array<Row, 2> aux{};
    std::array<HWND, 4> zone_color{}, zone_picker{};
    int rgb_zone = 0;
    std::array<LedColor, 6> committed_colors{};
    HWND rgb_power{}, picker_edit{};
    controls_panel::Panel controls;
    bool controls_page = false;
    bool dark = false;
    std::optional<unsigned> ec_brightness;
    bool brightness_pending = false;

    HWND rgb_divider{}, effect_label{}, timer{}, direction_label{}, devices{}, rgb_preview{},
        brightness_label{}, speed_label{};
    std::vector<HWND> rgb_controls;
    std::array<HWND, 6> modules{};
    hotkeys_panel::Panel hotkeys;
    bool hardware_page = false, cooling_page = false, hotkeys_page = false, collect_rgb_controls = false;
    std::unique_ptr<thermal_panel::Panel> thermal;
    bool thermal_page = false, cpu_page = false;
    std::optional<cooling::Mode> thermal_exit;
    bool verify_thermal_auto = false;
    cpu_energy::Panel cpu_energy_panel;
    cooling_panel::Panel cooling;
    std::optional<cooling::Request> cooling_pending;
    bool cooling_initial = true;
    std::atomic<bool> cooling_sample{false};
    SensorChannel next_channel = SensorChannel::CpuTemperature;
    ULONGLONG cooling_due = 0;
    int system_scroll = 0, system_content = 0, system_viewport = 0;
    bool fitting = false;
    int page = 0;
    bool ready = false, updating = false, close_pending = false, profiles_created = false,
         activation_armed = false, modal_dialog = false, visible_refresh_pending = false,
         focus_close_pending = false;
    rgb::EditQueue edits;
    unsigned failed_rgb = 0, effect_edits = 0;
    enum class Work {
        Idle,
        RGB,
        RGBBatch,
        TimerRead,
        TimerWrite,
        BrightnessRead,
        CoolingRead,
        CoolingWrite,
        SaveRgb
    };
    Work work = Work::Idle;
    std::thread worker;

    struct WorkResult {
        rgb::Preferences saved;
        unsigned succeeded = 0, failed = 0;
        std::optional<unsigned> timer_observed, ec_observed;
        std::optional<FansState> fans;
        std::optional<SensorChannel> channel;
        std::optional<uint16_t> sensor;
        uint64_t sensor_tick = 0;
        bool fans_read = false, save_ok = false, batch_ok = false, all_saved = false;
        std::string cooling_error, rgb_error;
        std::optional<cooling::Request> cooling_accepted;
        bool cooling_save_failed = false, rgb_unsaved = false;
    } result;

    std::optional<unsigned> timer_state;
    bool timer_requested = false;
    HPOWERNOTIFY source_notify{}, percent_notify{};
    rgb::Preferences saved, draft;
    bool rgb_unsaved = false;
    HFONT font{}, heading{}, help{}, value_font{}, battery_font{};
    HICON header_icon{};
    gdi_engine::WindowHeader header;
    std::wstring header_title, header_context, header_notice;
    gdi_engine::NoticeKind header_notice_kind = gdi_engine::NoticeKind::Info;
    gdi_engine::ColorPickerPanel picker;
    int dpi = 96;

    bool busy() const noexcept {
        return work != Work::Idle || settings_panel::busy();
    }
} ui;

struct UiUpdate {
    bool old = ui.updating;

    UiUpdate() {
        ui.updating = true;
    }

    ~UiUpdate() {
        ui.updating = old;
    }
};

struct ModalDialog {
    ModalDialog() {
        ui.modal_dialog = true;
    }

    ~ModalDialog() {
        ui.modal_dialog = false;
    }
};

struct Handle {
    HANDLE h = nullptr;

    ~Handle() {
        if (h)
            CloseHandle(h);
    }
};

// Same global hardware mutex as the existing libraries; nested acquisition is recursive on Windows.
void apply_lights(const rgb::Preferences &p, LedAvailability policy = LedAvailability::RequireAll) {
    auto adjusted = p;
    std::optional<unsigned> keyboard;
    if (p.devices[0].active) {
        auto e = *p.devices[0].active;
        auto m = rgb::remembered(p, LedTarget::Keyboard, e);
        keyboard = p.muted ? 0u : rgb::keyboard_brightness(m.brightness);
        if (!p.muted) {
            m.brightness = *keyboard ? *keyboard : 100u;
            rgb::remember(adjusted, LedTarget::Keyboard, m, true);
        }
    }
    auto batch = rgb::active_reports(adjusted);
    if (p.muted)
        batch.erase(std::remove_if(batch.begin(), batch.end(),
                                   [](const auto &l) { return l.target == LedTarget::Keyboard; }),
                    batch.end());
    if (batch.empty() && !keyboard)
        return;
    if (!batch.empty())
        set_lights(batch, policy);
    if (keyboard)
        set_keyboard_brightness(*keyboard, nullptr, true);
}

// Both logon and resume invoke this same full RGB restore path.
int restore() {
    Handle gate{CreateMutexW(nullptr, FALSE, predator_ipc::restore_gate)};
    if (!gate.h)
        return 2;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    std::optional<rgb::Preferences> snapshot;
    rgb::RestorePlan plan;
    for (unsigned attempt = 0; attempt < rgb::restore_attempts; ++attempt) {
        try {
            OperationLock transaction;
            auto current = preferences_store::load().lighting;
            if (!snapshot || rgb::preferences_changed(*snapshot, current)) {
                plan = rgb::restore_plan(current);
                snapshot = std::move(current);
            }
            for (unsigned i = 0; i < 3; ++i)
                if (plan.pending & (1u << i)) {
                    try {
                        set_lights(plan.targets[i]);
                        plan.a4_done(i);
                    } catch (...) {}
                }
            if (plan.needs_a0()) {
                try {
                    set_keyboard_brightness(*plan.keyboard, nullptr, true);
                    plan.a0_done(true);
                } catch (...) {
                    plan.a0_done(false);
                }
            }
            if (!plan.pending)
                return 0;
        } catch (...) {}
        if (attempt + 1 < rgb::restore_attempts)
            Sleep(3000u * (attempt + 1));
    }
    return 2;
}

// Use the same complete A4/A0 batch as the general illumination switch.
// One retry, no persistent process; reload preferences on each attempt.
int restore_after_unlock() {
    Handle gate{CreateMutexW(nullptr, FALSE, predator_ipc::restore_gate)};
    if (!gate.h)
        return 2;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    try {
        OperationLock transaction;
        apply_lights(preferences_store::load().lighting);
        return 0;
    } catch (...) {}
    Sleep(3000);
    // If the batch failed, retain independent recovery of available destinations.
    try {
        OperationLock transaction;
        auto plan = rgb::restore_plan(preferences_store::load().lighting);
        for (unsigned i = 0; i < 3; ++i)
            if (plan.pending & (1u << i)) {
                try {
                    set_lights(plan.targets[i]);
                    plan.a4_done(i);
                } catch (...) {}
            }
        if (plan.needs_a0()) {
            try {
                set_keyboard_brightness(*plan.keyboard, nullptr, true);
                plan.a0_done(true);
            } catch (...) {
                plan.a0_done(false);
            }
        }
        return plan.pending ? 2 : 0;
    } catch (...) {
        return 2;
    }
}

int px(int n) {
    return MulDiv(n, ui.dpi, 96);
}

HWND control(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h,
             int id = 0, DWORD ex = 0) {
    auto hnd = dark_ui::create_control(
        ex, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!hnd)
        throw std::runtime_error("Cannot create control");
    SendMessageW(hnd, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
    gdi_engine::attach_native_control(hnd, cls, style);
    if (ui.collect_rgb_controls)
        ui.rgb_controls.push_back(hnd);
    return hnd;
}

void add(HWND c, const wchar_t *s) {
    SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
}

void select(HWND c, int n) {
    SendMessageW(c, CB_SETCURSEL, n, 0);
}

int selected(HWND c) {
    return static_cast<int>(SendMessageW(c, CB_GETCURSEL, 0, 0));
}

void set_num(HWND h, unsigned n) {
    wchar_t old[16]{};
    GetWindowTextW(h, old, 16);
    auto value = std::to_wstring(n);
    if (value != old)
        SetWindowTextW(h, value.c_str());
}

std::wstring text(HWND h) {
    int n = GetWindowTextLengthW(h);
    if (n < 0 || n > 64)
        throw std::invalid_argument("Input too long");
    std::wstring s(static_cast<size_t>(n) + 1, L'\0');
    GetWindowTextW(h, s.data(), n + 1);
    s.resize(n);
    return s;
}

void set_color(HWND h, LedColor c) {
    wchar_t b[7]{};
    swprintf_s(b, L"%02X%02X%02X", unsigned(c.r), unsigned(c.g), unsigned(c.b));
    SetWindowTextW(h, b);
}

void visible(HWND h, bool yes) {
    if (h && ((GetWindowLongPtrW(h, GWL_STYLE) & WS_VISIBLE) != 0) != yes)
        ShowWindow(h, yes ? SW_SHOW : SW_HIDE);
}

int slider_pos(HWND h) {
    auto n = static_cast<int>(SendMessageW(h, TBM_GETPOS, 0, 0));
    return h == ui.keyboard.brightness ? n * 25 : n;
}

void slider_set(HWND h, unsigned n) {
    SendMessageW(h, TBM_SETPOS, TRUE, h == ui.keyboard.brightness ? rgb::keyboard_brightness(n) / 25 : n);
}

void slider_range(HWND h, unsigned lo, unsigned hi) {
    SendMessageW(h, TBM_SETRANGEMIN, FALSE, lo);
    SendMessageW(h, TBM_SETRANGEMAX, TRUE, hi);
    SendMessageW(h, TBM_SETTICFREQ, 1, 0);
    SendMessageW(h, TBM_SETPAGESIZE, 0, 1);
}

Row &current_row() {
    return ui.page == 0 ? ui.keyboard : ui.aux[ui.page - 1];
}

LedTarget target_for_page(int page) {
    return rgb::target_at(static_cast<size_t>(page));
}

Row &row_for_page(int page) {
    return page == 0 ? ui.keyboard : ui.aux[page - 1];
}

LedTarget row_target(const Row &r) {
    return &r == &ui.keyboard ? LedTarget::Keyboard : &r == &ui.aux[0] ? LedTarget::Button : LedTarget::Lid;
}

void row_values(Row &r) {
    UiUpdate update;
    r.last_brightness = slider_pos(r.brightness);
    r.last_speed = slider_pos(r.speed);
    set_num(r.brightness_value, static_cast<unsigned>(r.last_brightness));
    if (rgb::has_speed(r.mode))
        set_num(r.speed_value, static_cast<unsigned>(r.last_speed));
    else
        SetWindowTextW(r.speed_value, L"—");
}

void sync_row(Row &r) {
    UiUpdate update;
    const bool dyn = rgb::has_speed(r.mode), colored = rgb::color_count(row_target(r), r.mode) != 0;
    EnableWindow(r.speed, dyn);
    EnableWindow(r.speed_value, dyn);
    if (r.direction)
        EnableWindow(r.direction, rgb::has_direction(r.mode));
    if (r.color)
        EnableWindow(r.color, colored);
    if (r.picker)
        EnableWindow(r.picker, colored);
    row_values(r);
}

void sync_keyboard() {
    UiUpdate update;
    auto &r = ui.keyboard;
    sync_row(r);
    const auto n = rgb::color_count(LedTarget::Keyboard, r.mode);
    for (size_t i = 0; i < 4; ++i) {
        EnableWindow(ui.zone_color[i], i < n);
        EnableWindow(ui.zone_picker[i], i < n);
    }
}

void sync_rgb_actions() {
    UiUpdate update;
    const bool batch = ui.work == Ui::Work::RGBBatch;
    const bool editable = !ui.saved.muted && !batch;
    for (int i = 0; i < 3; ++i) {
        auto &r = row_for_page(i);
        EnableWindow(r.effect, editable);
        EnableWindow(r.brightness, editable);
        EnableWindow(r.brightness_value, editable);
        if (i == 0)
            sync_keyboard();
        else
            sync_row(r);
        if (!editable)
            for (auto c : {r.speed, r.speed_value, r.direction, r.color, r.picker})
                if (c)
                    EnableWindow(c, FALSE);
    }
    if (!editable)
        for (size_t i = 0; i < 4; ++i) {
            EnableWindow(ui.zone_color[i], FALSE);
            EnableWindow(ui.zone_picker[i], FALSE);
        }
    if (ui.rgb_power) {
        EnableWindow(ui.rgb_power, !batch);
        InvalidateRect(ui.rgb_power, nullptr, FALSE);
    }
    if (ui.rgb_preview && IsWindowVisible(ui.rgb_preview))
        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
}

void timer_display();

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

void page_display() {
    auto show_row = [](Row &r, bool show) {
        for (auto h : {r.effect, r.brightness, r.brightness_value})
            visible(h, show);
        visible(r.speed, show && rgb::has_speed(r.mode));
        visible(r.speed_value, show && rgb::has_speed(r.mode));
        visible(r.direction, show && rgb::has_direction(r.mode));
        const bool colored = rgb::color_count(row_target(r), r.mode) != 0;
        visible(r.color, show && colored);
        visible(r.picker, show && colored);
    };
    show_row(ui.keyboard, ui.page == 0);
    for (int i = 0; i < 2; ++i)
        show_row(ui.aux[i], ui.page == i + 1);
    auto &r = current_row();
    const auto n = rgb::color_count(target_for_page(ui.page), r.mode);
    const bool wave = rgb::has_direction(r.mode);
    visible(ui.direction_label, wave);
    visible(ui.speed_label, rgb::has_speed(r.mode));
    visible(ui.rgb_preview, true);
    visible(ui.rgb_divider, true);
    const auto l = settings::layout::rgb_layout(rgb::has_speed(r.mode), wave, n != 0);
    auto move = [&](HWND c, int x, int y, int w, int ht) {
        if (c)
            SetWindowPos(c, nullptr, px(x), px(y), px(w),
                         gdi_engine::is_rounded_dropdown(c) ? px(30) : px(ht), SWP_NOZORDER | SWP_NOACTIVATE);
    };
    const int width = settings::layout::half;
    const int right = 16 + width + 8;
    move(ui.effect_label, 16, l.effect_label, width, 18);
    move(r.effect, 16, l.effect, width, 250);
    const int speed_width = wave ? width : settings::layout::content;
    move(ui.speed_label, 16, l.speed_label, speed_width, 18);
    move(r.speed, 16, l.speed, speed_width - 58, 28);
    move(r.speed_value, 16 + speed_width - 48, l.speed, 48, 25);
    move(ui.brightness_label, right, l.brightness_label, width, 18);
    move(r.brightness, right, l.brightness, width - 58, 28);
    move(r.brightness_value, right + width - 48, l.brightness, 48, 25);
    move(ui.direction_label, right, l.direction_label, width, 18);
    move(r.direction, right, l.direction, width, 110);
    move(ui.rgb_divider, 16, l.divider, 586, 2);
    move(ui.rgb_preview, 16, l.preview, 586, l.preview_height);
    move(r.picker, 16, l.picker, 586, 26);
    move(r.color, 16, l.color, 586, 25);
    SetWindowTextW(ui.speed_label, ui.page == 0 ? L"Velocidad (1–9)" : L"Velocidad (1–5)");
    if (ui.rgb_zone >= static_cast<int>(n))
        ui.rgb_zone = 0;
    for (size_t i = 0; i < 4; ++i) {
        const int x = 16 + static_cast<int>(i) * 148;
        move(ui.zone_picker[i], x, l.picker, 142, 26);
        move(ui.zone_color[i], x, l.color, 142, 25);
        const bool show = ui.page == 0 && i < n;
        visible(ui.zone_color[i], show);
        visible(ui.zone_picker[i], show);
    }
    sync_rgb_actions();
    fit_window(GetParent(ui.devices));
    InvalidateRect(GetParent(ui.devices), nullptr, TRUE);
}

void populate_mode(int page, const rgb::Mode &m) {
    UiUpdate update;
    auto &r = row_for_page(page);
    r.mode = m.effect;
    select(r.effect, static_cast<int>(rgb::mode_index(m.effect)));
    slider_set(r.brightness, m.brightness);
    slider_set(r.speed, m.speed ? m.speed : 1);
    if (r.direction)
        select(r.direction, static_cast<int>(m.direction));
    if (page == 0) {
        for (size_t i = 0; i < 4; ++i) {
            ui.committed_colors[i] = m.colors[i];
            set_color(ui.zone_color[i], m.colors[i]);
            InvalidateRect(ui.zone_picker[i], nullptr, TRUE);
        }
        sync_keyboard();
    } else {
        ui.committed_colors[page + 3] = m.colors[0];
        set_color(r.color, m.colors[0]);
        InvalidateRect(r.picker, nullptr, TRUE);
        sync_row(r);
    }
}

void populate(const rgb::Preferences &p) {
    ui.draft = p;
    for (int page = 0; page < 3; ++page) {
        auto t = target_for_page(page);
        populate_mode(page, rgb::remembered(p, t, p.devices[page].active.value_or(LedEffect::Direct)));
    }
    if (ui.rgb_preview && IsWindowVisible(ui.rgb_preview))
        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
}

rgb::Mode collect_ui(int page) {
    const auto &r = row_for_page(page);
    auto t = target_for_page(page);
    rgb::Mode m;
    m.effect = r.mode;
    m.brightness = static_cast<unsigned>(slider_pos(r.brightness));
    m.speed = rgb::has_speed(m.effect) ? static_cast<unsigned>(slider_pos(r.speed)) : 0u;
    m.direction = rgb::has_direction(m.effect) ? static_cast<unsigned>(selected(r.direction)) : 0u;
    for (unsigned i = 0; i < rgb::color_count(t, m.effect); ++i)
        m.colors[i] = ui.committed_colors[page == 0 ? i : page + 3];
    (void)rgb::reports(t, m);
    return m;
}

void switch_mode(int page) {
    auto &r = row_for_page(page);
    int next = selected(r.effect);
    if (next < 0 || next >= static_cast<int>(page == 0 ? effects.size() : 4u))
        throw std::invalid_argument("Invalid effect selection");
    if (effects[next] == r.mode)
        return;
    auto t = target_for_page(page);
    rgb::remember(ui.draft, t, collect_ui(page), false);
    auto m = rgb::remembered(ui.draft, t, effects[next]);
    if (page == 0)
        m.brightness = static_cast<unsigned>(slider_pos(r.brightness));
    populate_mode(page, m);
}

void rgb_title(HWND h) {
    ui_status::show(h, ui.failed_rgb ? L"Iluminación sin confirmar" : L"Iluminación aplicada");
}

void timer_display();
void sync_settings();

void arm_rgb(HWND h) {
    KillTimer(h, RGB_DEBOUNCE);
    if (ui.busy() || ui.close_pending || !ui.edits.pending())
        return;
    auto delay = ui.edits.remaining(GetTickCount64());
    if (!SetTimer(h, RGB_DEBOUNCE, delay ? delay : 1, nullptr))
        throw std::runtime_error("RGB debounce timer failed");
}

void queue_rgb(HWND h, int page, bool brightness_only = false) {
    if (!ui.ready || ui.updating || ui.close_pending || ui.saved.muted || ui.work == Ui::Work::RGBBatch ||
        page < 0)
        return;
    if (ui.edits.mark(static_cast<unsigned>(page), GetTickCount64())) {
        if (!brightness_only)
            ui.effect_edits |= 1u << page;
        arm_rgb(h);
    }
}

// UI thread snapshots all requested device settings. A one-shot worker owns COM,
// HID; the UI never waits on the hardware mutex during edits.
void flush_rgb(HWND h, bool force = false) {
    KillTimer(h, RGB_DEBOUNCE);
    if (ui.busy())
        return;
    const auto pending = ui.edits.take(GetTickCount64(), force);
    if (!pending) {
        arm_rgb(h);
        return;
    }
    const auto effect_edits = ui.effect_edits & pending;
    ui.effect_edits &= ~pending;
    std::array<std::optional<rgb::Mode>, 3> desired;
    unsigned submitted = 0;
    for (int page = 0; page < 3; ++page) {
        const unsigned bit = 1u << page;
        if (!(pending & bit))
            continue;
        try {
            auto p = collect_ui(page);
            desired[page] = std::move(p);
            submitted |= bit;
        } catch (...) {
            ui.failed_rgb |= bit;
        }
    }
    if (!submitted) {
        rgb_title(h);
        sync_settings();
        return;
    }
    auto saved = ui.saved;
    ui.work = Ui::Work::RGB;
    timer_display();
    settings_panel::set_available(false);
    try {
        ui.worker = std::thread([saved = std::move(saved), desired = std::move(desired), submitted,
                                 effect_edits, unsaved = ui.rgb_unsaved]() mutable {
            Ui::WorkResult result;
            result.saved = std::move(saved);
            result.rgb_unsaved = unsaved;
            try {
                for (int page = 0; page < 3; ++page) {
                    const unsigned bit = 1u << page;
                    if (!(submitted & bit))
                        continue;
                    try {
                        auto next = result.saved;
                        rgb::remember(next, target_for_page(page), *desired[page], true);
                        OperationLock lock;
                        const bool brightness_only = (effect_edits & bit) == 0;
                        const auto route = rgb::brightness_route(target_for_page(page), brightness_only);
                        if (route.a0 && !route.a4) {
                            next = result.saved;
                            auto active = next.devices[0].active;
                            if (active) {
                                auto remembered = rgb::remembered(next, LedTarget::Keyboard, *active);
                                remembered.brightness = desired[page]->brightness;
                                rgb::remember(next, LedTarget::Keyboard, remembered, true);
                            }
                        }
                        if (route.a4) {
                            auto effect = *desired[page];
                            if (page == 0 && effect.brightness == 0)
                                effect.brightness = 100;
                            set_lights(rgb::reports(target_for_page(page), effect));
                        }
                        if (route.a0)
                            set_keyboard_brightness(desired[page]->brightness, nullptr, route.a4);
                        result.saved = std::move(next);
                        // Persist all applied RGB settings even if the GUI remains open during suspension.
                        result.rgb_unsaved = true;
                        preferences_store::save_lighting(result.saved);
                        result.rgb_unsaved = false;
                        result.succeeded |= bit;
                    } catch (const std::exception &e) {
                        result.failed |= bit;
                        result.rgb_error = e.what();
                    } catch (...) {
                        result.failed |= bit;
                        result.rgb_error = "Error RGB";
                    }
                }
            } catch (...) {
                result.failed |= submitted & ~result.succeeded;
            }
            ui.result = std::move(result);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        ui.failed_rgb |= submitted;
        timer_display();
        settings_panel::set_available(!ui.close_pending);
        rgb_title(h);
        throw;
    }
}

bool rgb_action_ready(HWND h) {
    if (ui.busy() || ui.edits.pending()) {
        ui_status::show(h, L"Operación pendiente");
        return false;
    }
    return true;
}

void start_rgb_batch(HWND h, rgb::Preferences next, std::optional<hotkeys_model::Preferences> hotkeys = {}) {
    if (!rgb_action_ready(h))
        return;
    auto batch = rgb::active_reports(next);
    if (batch.empty() && !hotkeys)
        throw std::invalid_argument("Empty RGB batch");
    auto previous = ui.saved;
    ui.work = Ui::Work::RGBBatch;
    if (hotkeys)
        for (auto c : ui.modules)
            EnableWindow(c, FALSE);
    sync_rgb_actions();
    timer_display();
    settings_panel::set_available(false);
    try {
        ui.worker = std::thread([previous = std::move(previous), next = std::move(next),
                                 batch = std::move(batch), hotkeys]() mutable {
            Ui::WorkResult r;
            r.saved = previous;
            try {
                OperationLock lock;
                try {
                    if (!batch.empty())
                        apply_lights(next);
                    if (hotkeys) {
                        preferences_store::save_all({next, *hotkeys});
                        r.all_saved = true;
                    } else
                        preferences_store::save_lighting(next);
                    r.saved = std::move(next);
                    r.batch_ok = true;
                } catch (const std::exception &e) {
                    r.rgb_error = e.what();
                    try {
                        auto old = rgb::active_reports(previous);
                        if (!batch.empty() && !old.empty())
                            apply_lights(previous);
                    } catch (...) {}
                }
            } catch (...) {}
            ui.result = std::move(r);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        for (auto c : ui.modules)
            EnableWindow(c, TRUE);
        sync_rgb_actions();
        timer_display();
        settings_panel::set_available(true);
        throw;
    }
}

void toggle_rgb_power(HWND h) {
    if (!rgb_action_ready(h))
        return;
    if (!rgb::complete(ui.saved)) {
        ui_status::show(h, L"Configuración RGB incompleta");
        return;
    }

    auto next = ui.saved;
    next.muted = !next.muted;
    start_rgb_batch(h, std::move(next));
}

void transfer_preferences(HWND h, bool importing) {
    if (!rgb_action_ready(h) || ui.hotkeys.worker_handle())
        return;
    wchar_t file[32768] = L"PredatorNative-settings.ini";
    if (importing)
        file[0] = 0;
    OPENFILENAMEW d{};
    d.lStructSize = sizeof(d);
    d.hwndOwner = h;
    d.lpstrFilter = L"Configuración INI\0*.ini\0Todos los archivos\0*.*\0\0";
    d.lpstrFile = file;
    d.nMaxFile = 32768;
    d.lpstrDefExt = L"ini";
    d.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (importing ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT);
    {
        ModalDialog modal;
        if (!(importing ? GetOpenFileNameW(&d) : GetSaveFileNameW(&d)))
            return;
    }
    try {
        if (importing) {
            preferences_store::import_settings(file);
            auto s = preferences_store::load();
            ui.dark = windows_theme::read_dark().value_or(false);
            dark_ui::set_theme(ui.dark);
            gdi_engine::set_container_background(h, dark_ui::bg);
            gdi_engine::set_window_theme(h, ui.dark);
            ui.header.set_dark(ui.dark);
            gdi_engine::apply_window_frame(h, ui.dark);
            ui.cooling.history.close_on_blur = s.cooling_close_on_blur;
            ui.saved = s.lighting;
            ui.rgb_unsaved = false;
            ui.failed_rgb = 0;
            populate(ui.saved);
            hotkeys_host::reload_preferences();
            if (ui.thermal && !thermal_panel::active())
                ui.thermal->reload();
            ui_status::show(h, L"Preferencias importadas; ajustes de hardware no aplicados");
        } else {
            if (ui.rgb_unsaved) {
                preferences_store::save_lighting(ui.saved);
                ui.rgb_unsaved = false;
            }
            preferences_store::export_settings(file);
            ui_status::show(h, L"Configuración exportada");
        }
    } catch (...) {
        ui_status::show(h, L"No se pudo transferir la configuración");
    }
}

void general_preferences(HWND h) {
    if (!rgb_action_ready(h) || ui.hotkeys.worker_handle())
        return;
    {
        ModalDialog modal;
        gdi_engine::DialogConfig dialog;
        dialog.title = L"Restaurar valores predeterminados";
        dialog.message =
            L"Restablece iluminación y teclas especiales. Conserva curvas térmicas, perfiles de Energía CPU y ajustes del firmware.";
        dialog.kind = gdi_engine::DialogKind::Confirmation;
        dialog.accept = L"Aceptar";
        dialog.cancel = L"Cancelar";
        if (gdi_engine::show_dialog(h, dialog) != gdi_engine::DialogResult::Accepted)
            return;
    }
    preferences_model::Settings next;
    start_rgb_batch(h, std::move(next.lighting), next.hotkeys);
}

int color_index(HWND edit) {
    if (!edit)
        return -1;
    for (int i = 0; i < 4; ++i)
        if (ui.zone_color[i] == edit)
            return i;
    for (int i = 0; i < 2; ++i)
        if (ui.aux[i].color == edit)
            return i + 4;
    return -1;
}

int color_page(int index) {
    return index < 4 ? 0 : index - 3;
}

void commit_color(HWND h, HWND edit, bool finish) {
    int index = color_index(edit);
    if (index < 0 || !ui.ready || ui.updating || ui.close_pending || !IsWindowEnabled(edit))
        return;
    auto picker = index < 4 ? ui.zone_picker[index] : ui.aux[index - 4].picker;
    if (picker)
        InvalidateRect(picker, nullptr, TRUE);
    auto parsed = rgb::parse_hex_color(text(edit));
    if (!parsed) {
        if (finish) {
            UiUpdate update;
            set_color(edit, ui.committed_colors[index]);
            if (picker)
                InvalidateRect(picker, nullptr, TRUE);
        }
        return;
    }
    const auto next = *parsed;
    auto &previous = ui.committed_colors[index];
    if (!rgb::same_color(previous, next)) {
        previous = next;
        queue_rgb(h, color_page(index));
        if (ui.rgb_preview)
            InvalidateRect(ui.rgb_preview, nullptr, FALSE);
    }
    // On focus loss normalize only a complete value; no new hardware request.
    if (finish) {
        UiUpdate update;
        set_color(edit, next);
    }
}

int slider_page(HWND slider) {
    if (!slider)
        return -1;
    if (slider == ui.keyboard.speed || slider == ui.keyboard.brightness)
        return 0;
    for (int i = 0; i < 2; ++i)
        if (slider == ui.aux[i].speed || slider == ui.aux[i].brightness)
            return i + 1;
    return -1;
}

// Numeric fields commit on Enter or focus loss, never while digits are incomplete.
// Programmatic slider updates do not queue writes through EN_CHANGE.
int numeric_page(HWND edit) {
    if (!edit)
        return -1;
    for (int page = 0; page < 3; ++page) {
        auto &r = page == 0 ? ui.keyboard : ui.aux[page - 1];
        if (edit == r.speed_value || edit == r.brightness_value)
            return page;
    }
    return -1;
}

void commit_number(HWND h, HWND edit) {
    int page = numeric_page(edit);
    if (page < 0 || !ui.ready || ui.updating || !IsWindowEnabled(edit) || ui.close_pending)
        return;
    auto &r = page == 0 ? ui.keyboard : ui.aux[page - 1];
    bool speed = edit == r.speed_value;
    auto slider = speed ? r.speed : r.brightness;
    auto old = static_cast<unsigned>(slider_pos(slider));
    auto next = rgb::parse_slider_value(text(edit), speed ? 1u : 0u,
                                        speed ? rgb::speed_max(target_for_page(page)) : 100u);
    if (!next || (!speed && page == 0 && !rgb::native_keyboard_brightness(*next))) {
        UiUpdate update;
        set_num(edit, old);
        return;
    }
    if (text(edit) != std::to_wstring(*next)) {
        UiUpdate update;
        set_num(edit, *next);
    }
    if (*next != old) {
        slider_set(slider, *next);
        if (speed)
            r.last_speed = static_cast<int>(*next);
        else
            r.last_brightness = static_cast<int>(*next);
        queue_rgb(h, page, !speed);
        if (ui.rgb_preview)
            InvalidateRect(ui.rgb_preview, nullptr, FALSE);
    }
}

// Local color preview; only an accepted value enters the existing RGB queue.

void invalidate_swatch(HWND edit) {
    const int i = color_index(edit);
    if (i < 0)
        return;
    auto swatch = i < 4 ? ui.zone_picker[i] : ui.aux[i - 4].picker;
    if (swatch)
        InvalidateRect(swatch, nullptr, FALSE);
}

void close_picker(HWND h, bool accept = false, bool resize = true) {
    (void)h;
    (void)accept;
    (void)resize;
    auto edit = ui.picker_edit;
    ui.picker.close();
    ui.picker_edit = nullptr;
    invalidate_swatch(edit);
}

void choose_color(HWND parent, HWND edit) {
    const int index = color_index(edit);
    if (index < 0 || !ui.ready || ui.updating || ui.close_pending || !IsWindowEnabled(edit))
        return;
    if (index < 4 && ui.rgb_zone != index) {
        auto prev = ui.rgb_zone;
        ui.rgb_zone = index;
        InvalidateRect(ui.zone_picker[prev], nullptr, FALSE);
        InvalidateRect(ui.zone_picker[index], nullptr, FALSE);
        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
    }
    const auto c = ui.committed_colors[index];
    if (ui.picker.hwnd()) {
        if (ui.picker_edit == edit)
            return;
        auto old = ui.picker_edit;
        if (ui.picker.update_color({c.r, c.g, c.b})) {
            ui.picker_edit = edit;
            invalidate_swatch(old);
            invalidate_swatch(edit);
            return;
        }
        close_picker(parent);
    }
    ui.picker_edit = edit;
    if (!ui.picker.open(
            parent, {c.r, c.g, c.b},
            [](void *ctx, gdi_engine::color_model::LedColor c) {
                auto h = static_cast<HWND>(ctx);
                auto edit = ui.picker_edit;
                try {
                    if (IsWindow(edit) && !ui.close_pending) {
                        set_color(edit, {c.r, c.g, c.b});
                        commit_color(h, edit, true);
                    }
                } catch (...) {
                    ui_status::show(h, L"No se pudo aplicar el color");
                }
                ui.picker_edit = nullptr;
                invalidate_swatch(edit);
            },
            parent, gdi_engine::ColorPickerDock::Left, false)) {
        ui.picker_edit = nullptr;
        ui_status::show(parent, L"No se pudo abrir el selector");
        return;
    }
    invalidate_swatch(edit);
}

void make_row(HWND h, Row &r, int id, bool keyboard) {
    r.effect =
        control(h, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 16, 157, 244, 250, id);
    for (size_t j = 0; j < (keyboard ? 9u : 4u); ++j)
        add(r.effect, effect_names[j]);
    r.speed = control(h, TRACKBAR_CLASSW, L"", TBS_NOTICKS | WS_TABSTOP, 16, 211, 194, 33, 400 + id);
    slider_range(r.speed, 1, rgb::speed_max(keyboard ? LedTarget::Keyboard : LedTarget::Button));
    r.speed_value = control(h, L"EDIT", L"", ES_NUMBER | ES_CENTER | ES_AUTOHSCROLL | WS_TABSTOP, 214, 211,
                            46, 24, 0, WS_EX_CLIENTEDGE);
    SendMessageW(r.speed_value, EM_SETLIMITTEXT, 3, 0);
    r.brightness = control(h, TRACKBAR_CLASSW, L"", (keyboard ? TBS_AUTOTICKS : TBS_NOTICKS) | WS_TABSTOP, 16,
                           266, 194, 28, 500 + id);
    slider_range(r.brightness, 0, keyboard ? 4 : 100);
    SendMessageW(r.brightness, TBM_SETPAGESIZE, 0, keyboard ? 1 : 10);
    r.brightness_value = control(h, L"EDIT", L"", ES_NUMBER | ES_CENTER | ES_AUTOHSCROLL | WS_TABSTOP, 214,
                                 266, 46, 24, 0, WS_EX_CLIENTEDGE);
    SendMessageW(r.brightness_value, EM_SETLIMITTEXT, 3, 0);
    if (keyboard) {
        r.direction = control(h, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 16, 317, 244, 110);
        add(r.direction, L"Izquierda");
        add(r.direction, L"Derecha");
    } else {
        r.color = control(h, L"EDIT", L"", ES_UPPERCASE | WS_TABSTOP | ES_CENTER, 16, 337, 118, 25, 0,
                          WS_EX_CLIENTEDGE);
        r.picker = control(h, L"BUTTON", L"Elegir color", BS_OWNERDRAW | WS_TABSTOP, 16, 303, 118, 32,
                           PICK_AUX + id - 201);
        SendMessageW(r.color, EM_SETLIMITTEXT, 6, 0);
    }
}

void draw_rgb_preview(const DRAWITEMSTRUCT &d) {
    const int b = ui.saved.muted ? 0 : slider_pos(current_row().brightness);
    const auto shade = [b](COLORREF c) {
        return b ? RGB(GetRValue(c) * b / 100, GetGValue(c) * b / 100, GetBValue(c) * b / 100) : RGB(8, 8, 8);
    };
    const auto color = [&](int i) {
        const auto c = ui.committed_colors[i];
        return shade(RGB(c.r, c.g, c.b));
    };
    constexpr COLORREF samples[] = {RGB(185, 40, 91), RGB(105, 81, 203), RGB(35, 140, 174),
                                    RGB(57, 183, 109)};
    if (ui.page == 0) {
        auto count = rgb::color_count(LedTarget::Keyboard, ui.keyboard.mode);
        std::array<COLORREF, 4> colors{};
        for (int i = 0; i < 4; ++i)
            colors[i] = count ? color(count == 4 ? i : 0) : shade(samples[i]);
        gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
            gdi_engine::draw_rgb_preview(item.hDC, item.rcItem, colors, count ? ui.rgb_zone : -1);
        });
    } else {
        const auto rgb_color = rgb::color_count(target_for_page(ui.page), current_row().mode)
                                   ? color(ui.page + 3)
                                   : shade(samples[2]);
        gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
            gdi_engine::draw_rgb_aux_preview(item.hDC, item.rcItem, ui.dpi, ui.page, rgb_color);
        });
    }
}

void draw_color(const DRAWITEMSTRUCT &d, HWND edit) {
    int index = color_index(edit);
    if (index < 0)
        return;
    const auto c = ui.committed_colors[index];
    bool selected = index < 4 && ui.page == 0 ? ui.rgb_zone == index : true;
    auto label = index < 4 ? L"Zona " + std::to_wstring(index + 1) : std::wstring(L"Color");
    gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
        gdi_engine::draw_color_swatch(item, RGB(c.r, c.g, c.b), selected, label.c_str());
    });
}

bool rgb_visible() noexcept {
    return !ui.hardware_page && !ui.cooling_page && !ui.hotkeys_page && !ui.cpu_page && !ui.controls_page;
}

void timer_display() {
    if (!ui.timer)
        return;
    const auto value = rgb::timer_switch_value(ui.timer_state, false);
    const bool show = ui.hardware_page && value.has_value();
    visible(ui.timer, show);
    if (!show)
        return;
    const wchar_t *caption = *value ? L"Activado" : L"Desactivado";
    const bool enabled = !ui.busy() && !ui.close_pending;
    bool changed = text(ui.timer) != caption;
    if (changed)
        SetWindowTextW(ui.timer, caption);
    if ((IsWindowEnabled(ui.timer) != FALSE) != enabled) {
        EnableWindow(ui.timer, enabled);
        changed = true;
    }
    if (changed)
        InvalidateRect(ui.timer, nullptr, FALSE);
}

void start_timer(HWND h, std::optional<unsigned> requested);

void start_brightness(HWND h) {
    if (ui.busy() || ui.close_pending)
        return;
    ui.brightness_pending = false;
    KillTimer(h, RGB_DEBOUNCE);
    ui.work = Ui::Work::BrightnessRead;
    timer_display();
    settings_panel::set_available(false);
    try {
        ui.worker = std::thread([] {
            Ui::WorkResult r;
            try {
                r.ec_observed = read_keyboard().brightness;
            } catch (...) {}
            ui.result = std::move(r);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        timer_display();
        settings_panel::set_available(!ui.close_pending);
        arm_rgb(h);
        throw;
    }
}

void sync_settings() {
    settings_panel::set_available(!ui.busy() && !ui.close_pending);
    if (ui.hardware_page && !ui.close_pending && !IsIconic(GetParent(ui.modules[0])) && !ui.busy() &&
        !ui.timer_requested) {
        ui.timer_requested = true;
        try {
            start_timer(GetParent(ui.modules[0]), {});
        } catch (...) {
            ui.timer_requested = false;
            throw;
        }
    }
    if (ui.brightness_pending && rgb_visible() && ui.page == 0 && !ui.close_pending &&
        !IsIconic(GetParent(ui.modules[0])) && !ui.busy() && !ui.edits.pending())
        start_brightness(GetParent(ui.modules[0]));
}

void start_timer(HWND h, std::optional<unsigned> requested) {
    if (ui.busy() || ui.close_pending)
        return;
    KillTimer(h, RGB_DEBOUNCE);
    ui.work = requested ? Ui::Work::TimerWrite : Ui::Work::TimerRead;
    timer_display();
    sync_settings();
    try {
        ui.worker = std::thread([requested] {
            Ui::WorkResult result;
            try {
                OperationLock lock;
                if (requested) {
                    try {
                        set_keyboard_timer(*requested != 0);
                        result.timer_observed = *requested;
                    } catch (const std::exception &e) {
                        result.rgb_error = e.what();
                    }
                } else {
                    auto state = read_keyboard();
                    result.timer_observed = state.timeout;
                    result.ec_observed = state.brightness;
                }
            } catch (...) {}
            ui.result = std::move(result);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        timer_display();
        sync_settings();
        arm_rgb(h);
        throw;
    }
}

bool cooling_visible(HWND h) {
    return ui.ready && IsWindowVisible(h) && ui.cooling_page && !ui.thermal_page &&
           cooling::monitor(true, false, thermal_panel::active() || (ui.thermal && ui.thermal->starting),
                            IsIconic(h) != FALSE, ui.close_pending);
}

void stop_cooling(HWND h) {
    if (ui.cooling_due || sensor_read_allowed(&ui.cooling_sample))
        ui.cooling.history.gap(GetTickCount64());
    ui.cooling_sample.store(false, std::memory_order_release);
    KillTimer(h, COOLING_TICK);
    ui.cooling_due = 0;
    ui.cooling_initial = true;
    ui.next_channel = SensorChannel::CpuTemperature;
}

void arm_cooling(HWND h, UINT delay = 0) {
    KillTimer(h, COOLING_TICK);
    ui.cooling_due = 0;
    if (cooling_visible(h)) {
        const UINT ms = delay ? delay : settings::cooling_interval_ms();
        ui.cooling_due = GetTickCount64() + ms;
        if (!SetTimer(h, COOLING_TICK, ms, nullptr))
            ui.cooling_due = 0;
    }
}

void cooling_enable(bool blocked) {
    ui.cooling.enable(blocked || thermal_panel::active());
}

void start_cooling(HWND h, std::optional<cooling::Request> request, bool full) {
    if (ui.busy() || thermal_panel::active() || (ui.thermal && ui.thermal->starting) ||
        (!request && !cooling_visible(h)))
        return;
    KillTimer(h, COOLING_TICK);
    ui.cooling_due = 0;
    KillTimer(h, RGB_DEBOUNCE);
    ui.cooling_sample.store(cooling_visible(h), std::memory_order_release);
    const bool verify = request && ui.verify_thermal_auto;
    if (request)
        ui.verify_thermal_auto = false;
    ui.work = request ? Ui::Work::CoolingWrite : Ui::Work::CoolingRead;
    cooling_enable(request.has_value() || full);
    sync_settings();
    timer_display();
    const auto channel = ui.next_channel;
    try {
        ui.worker = std::thread([request, full, channel, verify] {
            Ui::WorkResult result;
            result.fans_read = request.has_value() || full;
            try {
                OperationLock lock;
                if (thermal_panel::active()) {
                    result.fans_read = false;
                    result.cooling_error = "Thermal control active";
                    ui.result = std::move(result);
                    return;
                }
                if (!request && !sensor_read_allowed(&ui.cooling_sample)) {
                    result.fans_read = false;
                    ui.result = std::move(result);
                    return;
                }
                if (request) {
                    try {
                        if (verify && read_fans().behavior != 0x41)
                            throw std::runtime_error("Thermal AUTO not confirmed");
                        if (!cooling::valid(*request))
                            throw std::invalid_argument("Invalid fan request");
                        result.fans =
                            configure_fans(static_cast<uint16_t>(request->expected),
                                           request->mode == cooling::Mode::Manual ? request->mask : 0,
                                           request->mode == cooling::Mode::Maximum, request->cpu,
                                           request->gpu, request->channel);
                        result.cooling_accepted = *request;
                    } catch (const std::exception &e) {
                        result.cooling_error = e.what();
                    } catch (...) {
                        result.cooling_error = "Unknown fan error";
                    }
                }
                if (!request && result.fans_read) {
                    try {
                        result.fans = read_fans();
                    } catch (...) { /* Unknown initial fan state: keep controls fail-safe. */
                    }
                }
                if (!request && !full && sensor_read_allowed(&ui.cooling_sample)) {
                    result.channel = channel;
                    try {
                        result.sensor = read_sensor(channel, &ui.cooling_sample);
                    } catch (...) {}
                    result.sensor_tick = GetTickCount64();
                }
            } catch (const std::exception &e) {
                if (request)
                    result.cooling_error = e.what();
            } catch (...) {
                if (request)
                    result.cooling_error = "Unknown fan error";
            }
            if (result.cooling_accepted && result.cooling_accepted->mode == cooling::Mode::Manual) {
                try {
                    preferences_store::save_cooling(*result.cooling_accepted);
                } catch (...) {
                    result.cooling_save_failed = true;
                }
            }
            ui.result = std::move(result);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        cooling_enable(false);
        sync_settings();
        timer_display();
        arm_rgb(h);
        arm_cooling(h);
        throw;
    }
}

void pump_cooling(HWND h) {
    if (ui.busy())
        return;
    if (thermal_panel::active() || (ui.thermal && ui.thermal->starting)) {
        ui.cooling_pending.reset();
        stop_cooling(h);
        cooling_enable(true);
        return;
    }
    if (ui.cooling_pending) {
        auto request = *ui.cooling_pending;
        ui.cooling_pending.reset();
        start_cooling(h, request, true);
        return;
    }
    if (cooling_visible(h)) {
        const bool full = ui.cooling_initial;
        ui.cooling_initial = false;
        if (full) {
            ui.cooling.clear_rpms();
        }
        start_cooling(h, {}, full);
    }
}

void queue_cooling(HWND h, std::optional<cooling::Request> r) {
    if (!r || !cooling::valid(*r) || !cooling_visible(h) || ui.cooling_pending)
        return;
    ui.cooling_pending = r;
    cooling_enable(true);
    if (!ui.busy())
        pump_cooling(h);
}

void draw_module(const DRAWITEMSTRUCT &d) {
    int i = static_cast<int>(d.CtlID) - MODULE;
    bool active = i == (ui.cpu_page        ? 4
                        : ui.hotkeys_page  ? 3
                        : ui.hardware_page ? 2
                        : ui.controls_page ? 5
                        : ui.cooling_page  ? 1
                                           : 0);
    gdi_engine::paint_owner_item(
        d, [&](const DRAWITEMSTRUCT &item) { gdi_engine::draw_module_tile(item, i == 5 ? 6 : i, active); });
}

// Normal close drains pending edits and retries a failed persistence operation.
void finish_close(HWND h) {
    if (ui.cooling_pending && !ui.busy()) {
        pump_cooling(h);
        if (ui.busy())
            return;
    }
    flush_rgb(h, true);
    if (ui.busy())
        return;
    if (ui.hotkeys.worker_handle())
        return;
    if (!ui.rgb_unsaved) {
        DestroyWindow(h);
        return;
    }
    // Retry only if an accepted RGB change could not be persisted.
    ui.work = Ui::Work::SaveRgb;
    try {
        ui.worker = std::thread([saved = ui.saved] {
            Ui::WorkResult r;
            try {
                preferences_store::save_lighting(saved);
                r.save_ok = true;
            } catch (...) {}
            ui.result = std::move(r);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        throw;
    }
}

void finish_work(HWND h) {
    if (!ui.worker.joinable())
        return;
    ui.worker.join();
    auto work = ui.work;
    auto result = std::move(ui.result);
    ui.work = Ui::Work::Idle;
    if (work == Ui::Work::SaveRgb) {
        if (!result.save_ok)
            throw std::runtime_error("Preferences not saved");
        DestroyWindow(h);
        return;
    }
    if (work == Ui::Work::CoolingRead || work == Ui::Work::CoolingWrite) {
        if (result.cooling_accepted)
            ui.cooling.accepted(*result.cooling_accepted);
        if (result.cooling_save_failed && !ui.close_pending)
            ui_status::show(h, L"Refrigeración aplicada; no se pudo guardar la preferencia");
        if (result.fans_read && (work == Ui::Work::CoolingWrite || sensor_read_allowed(&ui.cooling_sample)))
            ui.cooling.observe(result.fans, work == Ui::Work::CoolingWrite);
        if (cooling_visible(h) && sensor_read_allowed(&ui.cooling_sample) && result.channel) {
            ui.next_channel = next_sensor(*result.channel);
            ui.cooling.record(*result.channel, result.sensor, result.sensor_tick);
        }
        ui.cooling_sample.store(false, std::memory_order_release);
        cooling_enable(ui.cooling_pending.has_value());
    } else if (work == Ui::Work::RGB || work == Ui::Work::RGBBatch)
        ui.saved = std::move(result.saved);
    if (work == Ui::Work::RGBBatch) {
        for (auto c : ui.modules)
            EnableWindow(c, TRUE);
        if (result.batch_ok) {
            ui.rgb_unsaved = false;
            if (result.all_saved) {
                hotkeys_host::reload_preferences();
                if (ui.thermal)
                    ui.thermal->reload();
            }
            ui.failed_rgb = 0;
            populate(ui.saved);
            if (rgb_visible())
                page_display();
            else
                sync_rgb_actions();
        } else {
            ui.failed_rgb = 7;
            sync_rgb_actions();
        }
        if (result.batch_ok)
            rgb_title(h);
        else if (!ui.close_pending)
            ui_status::show(h, result.rgb_error.empty()
                                   ? L"RGB parcial; preferencias conservadas"
                                   : std::wstring(result.rgb_error.begin(), result.rgb_error.end()).c_str());
    } else if (work == Ui::Work::RGB) {
        ui.rgb_unsaved = result.rgb_unsaved;
        ui.failed_rgb = (ui.failed_rgb & ~result.succeeded) | result.failed;
        if (!result.rgb_error.empty())
            ui_status::show(h, std::wstring(result.rgb_error.begin(), result.rgb_error.end()).c_str());
        else
            rgb_title(h);
    } else if (work == Ui::Work::TimerRead || work == Ui::Work::TimerWrite) {
        if (result.timer_observed)
            ui.timer_state = result.timer_observed;
        if (!result.rgb_error.empty())
            ui_status::show(h, std::wstring(result.rgb_error.begin(), result.rgb_error.end()).c_str());
        if (work == Ui::Work::TimerRead) {
            ui.ec_brightness = result.ec_observed;
        }
    } else if (work == Ui::Work::BrightnessRead) {
        if (result.ec_observed)
            ui.ec_brightness = result.ec_observed;
        if (result.ec_observed && ui.ec_brightness && rgb::native_keyboard_brightness(*ui.ec_brightness) &&
            !ui.saved.muted && !ui.edits.pending() && !ui.close_pending && rgb_visible() && ui.page == 0 &&
            !GetCapture() && GetFocus() != ui.keyboard.brightness_value) {
            if (slider_pos(ui.keyboard.brightness) != static_cast<int>(*ui.ec_brightness)) {
                UiUpdate update;
                slider_set(ui.keyboard.brightness, *ui.ec_brightness);
                row_values(ui.keyboard);
                InvalidateRect(ui.rgb_preview, nullptr, FALSE);
            }
        }
    }
    if (work == Ui::Work::RGB || work == Ui::Work::RGBBatch) {
        ui.ec_brightness.reset();
        if (rgb_visible() && ui.page == 0)
            ui.brightness_pending = true;
    }
    timer_display();
    if (ui.close_pending) {
        finish_close(h);
    } else {
        sync_settings();
        arm_rgb(h);
        if (ui.cooling_pending && !ui.busy())
            pump_cooling(h);
        else
            arm_cooling(h);
    }
    if (work == Ui::Work::CoolingWrite && !result.cooling_error.empty() && !ui.close_pending &&
        cooling_visible(h)) {
        const auto &e = result.cooling_error;
        const wchar_t *reason = nullptr;
        if (e == "Thermal AUTO not confirmed")
            reason = L"AUTO no confirmado; selecciona Automático";
        else if (e == "Fan behavior changed" || e == "Manual mode changed")
            reason = L"Modo cambiado; selecciona de nuevo";
        else if (e == "Fan transaction failed; AUTO recovery not confirmed; restore AUTO immediately")
            reason = L"Restablece Automático de inmediato";
        else if (e == "Fan readback mismatch; inspect and restore AUTO" ||
                 e == "Manual fan readback mismatch")
            reason = L"Modo no confirmado; comprueba Automático";
        std::wstring message = reason ? reason : L"Refrigeración: operación no confirmada";
        ui_status::show(h, message.c_str());
    }
}

void draw_timer(const DRAWITEMSTRUCT &d) {
    const auto value = rgb::timer_switch_value(ui.timer_state, false);
    gdi_engine::paint_host_toggle(d, value.value_or(false), value.has_value());
}

void show_page(HWND h, int module, int page, bool initial = false);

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

void make_ui(HWND h) {
    auto stored = preferences_store::load();
    ui.dark = windows_theme::read_dark().value_or(false);
    dark_ui::set_theme(ui.dark);
    gdi_engine::set_window_theme(h, ui.dark);
    gdi_engine::set_container_background(h, dark_ui::bg);
    ui.font = gdi_engine::create_font(ui.dpi, dark_ui::text_px);
    ui.heading = gdi_engine::create_font(ui.dpi, dark_ui::text_px);
    ui.help = gdi_engine::create_font(ui.dpi, dark_ui::help_px);
    ui.value_font = gdi_engine::create_font(ui.dpi, dark_ui::value_px);
    ui.battery_font = gdi_engine::create_font(ui.dpi, dark_ui::battery_px);

    if (!ui.font || !ui.heading || !ui.help || !ui.value_font || !ui.battery_font)
        throw std::runtime_error("Cannot create font");
    ui.header_icon = static_cast<HICON>(
        LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, px(22), px(22), 0));
    ui.header_title = L"PredatorNative";
    const gdi_engine::HeaderButton buttons[] = {
        {900, L"Tema", gdi_engine::HeaderCommand::Action,
         [](HDC dc, RECT r, COLORREF ink, COLORREF paper, void *) {
             gdi_engine::draw_list_glyph(
                 dc, ui.dark ? gdi_engine::ListGlyph::Sun : gdi_engine::ListGlyph::Moon, r, ink, paper);
         }},
        {901, L"Créditos", gdi_engine::HeaderCommand::Action,
         [](HDC dc, RECT r, COLORREF ink, COLORREF paper, void *) {
             gdi_engine::predator_action_icon<dark_ui::PG::ActionInfo>(dc, r, ink, paper);
         }},
        {0, L"Cerrar", gdi_engine::HeaderCommand::Close}};
    gdi_engine::HeaderConfig cfg;
    cfg.title = ui.header_title.c_str();
    cfg.icon = ui.header_icon;
    cfg.buttons = buttons;
    cfg.count = 3;
    cfg.dark = ui.dark;
    if (!ui.header.create(h, cfg))
        throw std::runtime_error("Cannot create GDIEngine header");
    ui.header.place(px(settings::layout::width), ui.dpi);
    ui.header.set_right_text(L"--:--", 48);

    const wchar_t *modules[] = {L"Iluminación", L"Refrigeración", L"Sistema",
                                L"Perfiles",    L"Energía CPU",   L"Controles"};
    int pos = 0;
    for (int i : {5, 3, 1, 0, 4, 2}) {
        ui.modules[i] =
            control(h, L"BUTTON", modules[i], BS_OWNERDRAW | WS_TABSTOP, 16 + 98 * pos++,
                    settings::layout::navigation_top, 96, settings::layout::navigation_height, MODULE + i);
    }
    ui.collect_rgb_controls = true;
    ui.devices = control(h, WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS | TCS_FIXEDWIDTH, 16,
                         settings::layout::devices_y, 586, 34, DEVICES);
    for (auto n : {L"Teclado", L"Botón de perfiles", L"Logotipo de la tapa"}) {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<wchar_t *>(n);
        if (TabCtrl_InsertItem(ui.devices, TabCtrl_GetItemCount(ui.devices), &item) == -1)
            throw std::runtime_error("Cannot create device tab");
    }
    TabCtrl_SetCurSel(ui.devices, 0);
    TabCtrl_SetItemSize(ui.devices, px(193), px(30));
    dark_ui::rgb_tabs(ui.devices);
    ui.rgb_divider = control(h, L"STATIC", L"", SS_ETCHEDHORZ, 16, 273, 488, 2);
    ui.effect_label = control(h, L"STATIC", L"Efecto", 0, 16, 109, 244, 18);
    ui.speed_label = control(h, L"STATIC", L"Velocidad", 0, 16, 161, 244, 18);
    ui.brightness_label = control(h, L"STATIC", L"Brillo (%)", 0, 16, 211, 370, 18);
    ui.direction_label = control(h, L"STATIC", L"Dirección", 0, 16, 286, 244, 18);
    make_row(h, ui.keyboard, 200, true);
    make_row(h, ui.aux[0], 201, false);
    make_row(h, ui.aux[1], 202, false);
    ui.rgb_preview = control(h, L"STATIC", L"Vista de zonas", SS_OWNERDRAW, 16, 281, 586, 116, RGB_PREVIEW);
    for (auto pair :
         {std::pair<HWND, gdi_engine::ActionIconPainter>{
              ui.effect_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelEffects>},
          {ui.brightness_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelBrightness>},
          {ui.speed_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelSpeed>},
          {ui.direction_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelDirection>}})
        if (!gdi_engine::attach_painted_label(pair.first, {false, pair.second}))
            throw std::runtime_error("RGB label");
    for (size_t i = 0; i < 4; ++i) {
        int x = 16 + static_cast<int>(i) * 148;
        ui.zone_picker[i] = control(h, L"BUTTON", L"Elegir color", BS_OWNERDRAW | WS_TABSTOP, x, 303, 118, 32,
                                    PICK_ZONE + static_cast<int>(i));
        ui.zone_color[i] = control(h, L"EDIT", L"", ES_UPPERCASE | WS_TABSTOP | ES_CENTER, x, 337, 118, 25, 0,
                                   WS_EX_CLIENTEDGE);
        SendMessageW(ui.zone_color[i], EM_SETLIMITTEXT, 6, 0);
    }
    // General RGB switch belongs above the device selector.
    auto general =
        control(h, L"STATIC", L"Iluminación general", 0, 16, settings::layout::rgb_actions_y + 5, 405, 23);
    SendMessageW(general, WM_SETFONT, reinterpret_cast<WPARAM>(ui.heading), TRUE);
    if (!gdi_engine::attach_painted_label(
            general, {false, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelBrightness>}))
        throw std::runtime_error("RGB label");
    ui.rgb_power = control(h, L"BUTTON", L"Iluminación general", BS_OWNERDRAW | WS_TABSTOP, 562,
                           settings::layout::rgb_actions_y + 3, 40, 24, RGB_POWER);
    ui.collect_rgb_controls = false;

    ui.cooling.history.close_on_blur = stored.cooling_close_on_blur;
    ui.saved = stored.lighting;
    ui.rgb_unsaved = false;
    populate(ui.saved);
    ui.ready = true;
    DWORD_PTR last = 0;
    if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr))
        SendMessageTimeoutW(host, predator_ipc::page_get_message, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 150,
                            &last);
    show_page(h, last >= 1 && last <= 6 ? static_cast<int>(last - 1) : 5, 0, true);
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

void ensure_thermal(HWND h) {
    if (ui.thermal)
        return;
    auto panel = std::make_unique<thermal_panel::Panel>();
    try {
        panel->create(h, ui.font, ui.heading, ui.help, ui.dpi,
                      settings::layout::panel_top + cooling_panel::Panel::mode_height);
    } catch (...) {
        if (panel->panel)
            DestroyWindow(panel->panel);
        throw;
    }
    panel->history = &ui.cooling.history;
    ui.thermal = std::move(panel);
}

void show_thermal_mode(HWND h, bool on) {
    if (on)
        ensure_thermal(h);
    ui.cooling.history.gap(GetTickCount64());
    if (on)
        stop_cooling(h);
    ui.thermal_page = on;
    for (auto c : ui.modules)
        InvalidateRect(c, nullptr, FALSE);
    ui.cooling.set_thermal(on);
    if (ui.thermal)
        ui.thermal->show(on && !IsIconic(h));
    if (!on) {
        ui.cooling.update_history_hint();
        ui.cooling_initial = true;
        ui.cooling.observe({}, true);
        ui.cooling.clear_rpms();
        cooling_enable(true);
    }
    fit_window(h);
}

void exit_thermal_mode(HWND h, cooling::Mode m, bool verify) {
    show_thermal_mode(h, false);
    ui.verify_thermal_auto = verify;
    queue_cooling(h, ui.cooling.request_for(m, verify ? 0x41u : 0u));
    if (!ui.cooling_pending && ui.work != Ui::Work::CoolingWrite) {
        ui.verify_thermal_auto = false;
        arm_cooling(h, 1);
    }
}

void select_cooling_mode(HWND h) {
    int i = ui.cooling.selected_mode();
    if (i < 0 || i > 3)
        return;
    if (ui.thermal_exit || (ui.thermal && ui.thermal->starting)) {
        ui.cooling.select_mode();
        return;
    }
    if (i == 3) {
        if (ui.thermal_page)
            return;
        if (ui.cooling_pending || ui.work == Ui::Work::CoolingWrite) {
            ui.cooling.select_mode();
            return;
        }
        show_thermal_mode(h, true);
        return;
    }
    if (!ui.thermal_page) {
        queue_cooling(h, ui.cooling.request_mode());
        return;
    }
    auto m = static_cast<cooling::Mode>(i);
    ui.cooling.select_mode();
    if (thermal_panel::active()) {
        if (thermal_runtime::stop()) {
            ui.thermal_exit = m;
            EnableWindow(ui.thermal->toggle, FALSE);
            ui_status::show(h, L"Deteniendo control térmico…");
        } else
            ui_status::show(h, L"No se pudo detener el control térmico");
        return;
    }
    exit_thermal_mode(h, m, false);
}

void show_page(HWND h, int module, int page, bool initial) {
    if (!initial && ((module == 0 && rgb_visible() && ui.page == page) || (module == 1 && ui.cooling_page) ||
                     (module == 2 && ui.hardware_page) || (module == 3 && ui.hotkeys_page) ||
                     (module == 4 && ui.cpu_page) || (module == 5 && ui.controls_page)))
        return;
    close_picker(h, false, false);
    ui_status::context(h, L"");
    ui_status::show(h, L"");
    const int previous_module = ui.controls_page   ? 5
                                : ui.cpu_page      ? 4
                                : ui.hotkeys_page  ? 3
                                : ui.hardware_page ? 2
                                : ui.cooling_page  ? 1
                                                   : 0;
    if (module == 5 && !ui.controls.panel)
        ui.controls.create(h, ui.font, ui.value_font, ui.dpi, settings::layout::panel_top);
    if (module == 4 && !ui.cpu_energy_panel.panel)
        ui.cpu_energy_panel.create(h, ui.font, ui.dpi, settings::layout::panel_top);
    if (module == 1 && !ui.cooling.panel)
        ui.cooling.create(h, ui.font, ui.value_font, ui.help, ui.dpi, settings::layout::panel_top);
    if (module == 3 && !ui.profiles_created) {
        ui.hotkeys.create(h, ui.font, ui.heading, ui.value_font, ui.battery_font, ui.dpi,
                          settings::layout::panel_top);
        ui.profiles_created = true;
    }
    if (module == 2 && !settings_panel::window()) {
        auto panel = settings_panel::create(h, ui.font, ui.heading, ui.help, ui.dpi);
        control(panel, L"STATIC", L"Temporizador del teclado", SS_CENTERIMAGE, 16, settings::layout::timer_y,
                234, 24);
        ui.timer = control(panel, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 266,
                           settings::layout::timer_y + 2, 40, 20, TIMER_SWITCH);
        visible(ui.timer, false);
        EnableWindow(ui.timer, FALSE);
    }
    commit_number(h, GetFocus());
    commit_color(h, GetFocus(), true);
    queue_cooling(h, ui.cooling.request_speed(GetFocus(), true, true));
    const bool entering_cooling = module == 1 && !ui.cooling_page;
    const bool entering_keyboard = module == 0 && page == 0 && (initial || !rgb_visible() || ui.page != 0);
    if (entering_keyboard) {
        ui.ec_brightness.reset();
        ui.brightness_pending = true;
    } else if (module != 0 || page != 0)
        ui.brightness_pending = false;
    if (module != 2 && ui.hardware_page) {
        scroll_system(h, 0);
        ui.system_scroll = 0;
    }
    if (module != 1) {
        if (ui.cooling_page)
            ui.cooling.history.gap(GetTickCount64());
        stop_cooling(h);
        ui.thermal_exit.reset();
    }
    {
        UiUpdate update;
        ui.hardware_page = module == 2;
        ui.cooling_page = module == 1;
        ui.hotkeys_page = module == 3;
        ui.thermal_page = module == 1 && (ui.thermal_page || thermal_panel::active() ||
                                          (ui.thermal && ui.thermal->starting));
        if (ui.thermal_page)
            ensure_thermal(h);
        ui.controls_page = module == 5;
        ui.controls.show(ui.controls_page);
        ui.cpu_page = module == 4;
        ui.cpu_energy_panel.show(ui.cpu_page);
        if (ui.thermal)
            ui.thermal->show(ui.thermal_page);
        if (ui.profiles_created)
            ui.hotkeys.show(ui.hotkeys_page);
        settings_panel::show(ui.hardware_page && !IsIconic(h));
        if (ui.cooling_page)
            ui.cooling.set_thermal(ui.thermal_page);
        ui.cooling.show(ui.cooling_page);
        for (auto child : ui.rgb_controls)
            visible(child, module == 0);
        if (module == 0) {
            if (ui.page != page)
                ui.rgb_zone = 0;
            ui.page = page;
            page_display();
        }
        for (auto c : ui.modules)
            InvalidateRect(c, nullptr, FALSE);
    }
    KillTimer(h, BRIGHTNESS_TICK);
    if (module == 0 && page == 0)
        SetTimer(h, BRIGHTNESS_TICK, 1000, nullptr);
    sync_battery_events(h);
    timer_display();
    sync_settings();
    if (entering_cooling && !ui.thermal_page) {
        ui.cooling_initial = true;
        ui.cooling.observe({});
        ui.cooling.clear_rpms();
        cooling_enable(true);
        arm_cooling(h, 1);
    } else if (!ui.cooling_page)
        stop_cooling(h);
    if (module != previous_module)
        if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr)) {
            DWORD_PTR ack = 0;
            SendMessageTimeoutW(host, predator_ipc::page_set_message, static_cast<WPARAM>(module), 0,
                                SMTO_ABORTIFHUNG | SMTO_BLOCK, 150, &ack);
        }
    if (module != 0)
        fit_window(h);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

// Aplica el tema a la aplicación; la preferencia es la de Windows.
void apply_theme(HWND h, bool dark) {
    if (ui.dark == dark)
        return;
    ui.dark = dark;
    dark_ui::set_theme(ui.dark);
    gdi_engine::set_container_background(h, dark_ui::bg);
    gdi_engine::set_window_theme(h, ui.dark);
    ui.header.set_dark(ui.dark);
    gdi_engine::apply_window_frame(h, ui.dark);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    try {
        LRESULT frame_result{};
        if (gdi_engine::window_frame_message(h, msg, w, l, frame_result))
            return frame_result;
        switch (msg) {
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            return dark_ui::colors(msg, w, l);
        case WM_CREATE:
            make_ui(h);
            return 0;
        case ui_status::context_message: {
            auto text = reinterpret_cast<const wchar_t *>(l);
            ui.header_context = text ? text : L"";
            if (ui.header_notice.empty())
                ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
            return 0;
        }
        case ui_status::message: {
            auto text = reinterpret_cast<const wchar_t *>(l);
            auto kind = gdi_engine::NoticeKind::Info;
            std::wstring_view v = text ? text : L"";
            if (v.find(L"Error") != v.npos)
                kind = gdi_engine::NoticeKind::Error;
            else if (v.find(L"No se") != v.npos || v.find(L"sin confirmar") != v.npos ||
                     v.find(L"no confirmado") != v.npos || v.find(L"no aplicad") != v.npos)
                kind = gdi_engine::NoticeKind::Warning;
            else if (v.find(L"aplicad") != v.npos || v.find(L"guardad") != v.npos)
                kind = gdi_engine::NoticeKind::Success;
            auto rank = [](auto k) {
                return k == gdi_engine::NoticeKind::Error     ? 3
                       : k == gdi_engine::NoticeKind::Warning ? 2
                       : k == gdi_engine::NoticeKind::Success ? 1
                                                              : 0;
            };
            if (!v.empty() && !ui.header_notice.empty() && rank(kind) < rank(ui.header_notice_kind))
                return 0;
            KillTimer(h, HEADER_NOTICE_TICK);
            ui.header_notice = v;
            ui.header_notice_kind = kind;
            if (v.empty())
                ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
            else {
                ui.header.set_status(kind, ui.header_notice.c_str());
                SetTimer(h, HEADER_NOTICE_TICK, 4500, nullptr);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);

        case WM_ACTIVATE:
            if (LOWORD(w) != WA_INACTIVE)
                ui.activation_armed = true;
            else
                queue_focus_close(h);
            break;
        case focus_close_message:
            ui.focus_close_pending = false;
            if (close_on_focus_loss() && GetAncestor(GetForegroundWindow(), GA_ROOTOWNER) != h)
                SendMessageW(h, WM_CLOSE, 0, 0);
            return 0;
        case refresh_visible_message:
            ui.visible_refresh_pending = false;
            if (ui.ready && IsWindowVisible(h) && !IsIconic(h) && !ui.close_pending) {
                if (ui.cooling_page && ui.thermal_page && ui.thermal)
                    ui.thermal->show(true);
                if (cooling_visible(h) && !ui.cooling_due && !ui.busy())
                    arm_cooling(h, ui.cooling_initial ? 1 : 0);
                if (ui.hardware_page) {
                    settings_panel::show(true);
                    sync_battery_events(h);
                }
                sync_settings();
            }
            return 0;
        case WM_ACTIVATEAPP:
            if (!w)
                queue_focus_close(h);
            break;
        case WM_SYSKEYDOWN:
            if (w == VK_F4 && (l & (1L << 29))) {
                PostMessageW(h, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        case WM_SYSCOMMAND:
            if ((w & 0xfff0) == SC_MOVE || (w & 0xfff0) == SC_SIZE)
                return 0;
            if ((w & 0xfff0) == SC_MINIMIZE) {
                PostMessageW(h, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        case WM_PAINT:
            if (ui.hotkeys_page) {
                gdi_engine::PaintScope ps(h);
                gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) { ui.hotkeys.paint(dc); });
                return 0;
            }
            break;
        case predator_ipc::thermal_state_message: {
            const bool running = thermal_panel::active();
            if (running) {
                ui.cooling_pending.reset();
                stop_cooling(h);
                if (ui.cooling_page && !ui.thermal_page)
                    show_thermal_mode(h, true);
            }
            if (ui.thermal) {
                ui.thermal->state_changed(w);
                if (running && ui.thermal_exit)
                    EnableWindow(ui.thermal->toggle, FALSE);
            }
            if (!running && ui.thermal_exit) {
                auto target = *ui.thermal_exit;
                ui.thermal_exit.reset();
                if (cooling::thermal_exit_confirmed(running, static_cast<unsigned>(w)) && ui.cooling_page &&
                    ui.thermal_page && !ui.close_pending) {
                    ui_status::show(h, L"");
                    exit_thermal_mode(h, target, true);
                } else
                    ui_status::show(h, L"Control térmico detenido sin confirmación de AUTO");
            }
            return 0;
        }
        case hotkeys_host::profile_error_message:
            ui_status::show(h, L"Perfil no confirmado");
            return 0;
        case predator_ipc::mic_state_message:
            if (ui.controls_page && ui.controls.panel)
                ui.controls.refresh_audio(false);
            return 0;
        case predator_ipc::touchpad_state_message:
            if (ui.controls_page && ui.controls.panel)
                ui.controls.touch_state(static_cast<unsigned>(w));
            return 0;
        case predator_ipc::touchpad_result_message:
            if (ui.controls.panel) {
                ui.controls.touch_pending = false;
                ui.controls.touch_state(static_cast<unsigned>(l));
                if (ui.controls_page && w != 1)
                    ui_status::show(h,
                                    w == 2 ? L"Bloqueo físico; usa Fn" : L"No se pudo cambiar el touchpad");
            }
            return 0;
        case hotkeys_host::state_message:
            ui.hotkeys.state_changed();
            return 0;
        case hotkeys_host::profile_message:
            if (!ui.close_pending)
                ui.hotkeys.refresh();
            return 0;
        case WM_VSCROLL:
            if (!l && ui.hardware_page) {
                SCROLLINFO si{sizeof(si), SIF_TRACKPOS};
                GetScrollInfo(h, SB_VERT, &si);
                int pos = ui.system_scroll;
                switch (LOWORD(w)) {
                case SB_LINEUP:
                    pos -= px(24);
                    break;
                case SB_LINEDOWN:
                    pos += px(24);
                    break;
                case SB_PAGEUP:
                    pos -= ui.system_viewport;
                    break;
                case SB_PAGEDOWN:
                    pos += ui.system_viewport;
                    break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION:
                    pos = si.nTrackPos;
                    break;
                case SB_TOP:
                    pos = 0;
                    break;
                case SB_BOTTOM:
                    pos = ui.system_content;
                    break;
                default:
                    return 0;
                }
                scroll_system(h, pos);
                return 0;
            }
            break;
        case WM_MOUSEWHEEL:
            if (ui.hardware_page && ui.system_content > ui.system_viewport) {
                scroll_system(h, ui.system_scroll - MulDiv(GET_WHEEL_DELTA_WPARAM(w), px(72), WHEEL_DELTA));
                return 0;
            }
            break;
        case WM_DISPLAYCHANGE:
            ui.controls.display_dirty = true;
            [[fallthrough]];
        case WM_EXITSIZEMOVE:
            if (ui.ready)
                fit_window(h);
            break;
        case WM_SIZE:
            if (w == SIZE_MINIMIZED)
                KillTimer(h, HEADER_CLOCK_TICK);
            else if (ui.ready)
                PostMessageW(h, WM_TIMER, HEADER_CLOCK_TICK, 0);
            if (ui.header.hwnd()) {
                RECT rc{};
                GetClientRect(h, &rc);
                ui.header.place(rc.right, ui.dpi);
            }
            if (ui.ready && !ui.fitting) {
                if (w == SIZE_MINIMIZED) {
                    ui.cpu_energy_panel.show(false);
                    ui.controls.show(false);
                    if (ui.thermal)
                        ui.thermal->show(false);
                    KillTimer(h, BRIGHTNESS_TICK);
                    ui.hotkeys.visible(false);
                    stop_cooling(h);
                    if (ui.hardware_page)
                        settings_panel::show(false);
                    stop_battery_events(h);
                } else {
                    if (ui.cooling_page) {
                        RECT actual{};
                        GetClientRect(h, &actual);
                        ui.cooling.resize_viewport(actual.bottom - px(settings::layout::panel_top),
                                                   actual.right);
                        if (ui.thermal && ui.thermal_page)
                            ui.thermal->resize_viewport(actual.bottom - px(settings::layout::panel_top +
                                                                           cooling_panel::Panel::mode_height),
                                                        actual.right);
                    }
                    if (ui.cpu_page)
                        ui.cpu_energy_panel.show(true);
                    if (ui.controls_page)
                        ui.controls.show(true);
                    if (ui.thermal && ui.thermal_page)
                        ui.thermal->show(true);
                    if (ui.hotkeys_page)
                        ui.hotkeys.visible(true);
                    if (ui.hardware_page) {
                        settings_panel::show(true);
                        sync_battery_events(h);
                        sync_settings();
                    }
                    if (ui.cooling_page && IsIconic(h) == FALSE && ui.cooling_initial)
                        queue_visible_refresh(h);
                    if (rgb_visible() && ui.page == 0)
                        SetTimer(h, BRIGHTNESS_TICK, 1000, nullptr);
                }
            }
            break;
        case WM_SHOWWINDOW:
            if (w)
                PostMessageW(h, WM_TIMER, HEADER_CLOCK_TICK, 0);
            else
                KillTimer(h, HEADER_CLOCK_TICK);
            if (ui.ready) {
                if (ui.controls_page)
                    ui.controls.show(w != 0);
                if (!w && ui.thermal && ui.thermal_page)
                    ui.thermal->show(false);
                ui.hotkeys.visible(w != 0);
                if (!w) {
                    KillTimer(h, BRIGHTNESS_TICK);
                    stop_cooling(h);
                } else
                    queue_visible_refresh(h);
                if (w && rgb_visible() && ui.page == 0)
                    SetTimer(h, BRIGHTNESS_TICK, 1000, nullptr);
            }
            break;
        case WM_POWERBROADCAST: {
            if (w == PBT_APMSUSPEND) {
                PostMessageW(h, WM_CLOSE, 0, 0);
                return TRUE;
            }
            bool refresh =
                w == PBT_APMPOWERSTATUSCHANGE || w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND;
            if (w == PBT_POWERSETTINGCHANGE && l) {
                const auto *data = reinterpret_cast<const POWERBROADCAST_SETTING *>(l);
                refresh = IsEqualGUID(data->PowerSetting, acdc_source) ||
                          IsEqualGUID(data->PowerSetting, battery_percent);
            }
            if (refresh && ui.controls_page)
                ui.controls.request();
            if (refresh && ui.hotkeys_page && !ui.close_pending)
                ui.hotkeys.refresh();
            if (refresh && battery_visible()) {
                // One shot: give the battery driver time to publish the changed state.
                if (!SetTimer(h, BATTERY_DEBOUNCE, 500, nullptr))
                    settings_panel::refresh_battery();
            }
            return TRUE;
        }
        case settings_panel::layout_changed_message:
            if (ui.controls_page || ui.hardware_page || ui.hotkeys_page || ui.thermal_page) {
                ui.system_scroll = 0;
                fit_window(h);
            }
            sync_battery_events(h);
            return 0;
        case settings_panel::work_started_message:
            KillTimer(h, RGB_DEBOUNCE);
            timer_display();
            return 0;
        case WM_TIMECHANGE:
            refresh_header_clock(h);
            return 0;
        case WM_TIMER:
            if (w == HEADER_CLOCK_TICK) {
                refresh_header_clock(h);
                return 0;
            }
            if (w == HEADER_NOTICE_TICK) {
                KillTimer(h, HEADER_NOTICE_TICK);
                ui.header_notice.clear();
                ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
                return 0;
            }
            if (w == BRIGHTNESS_TICK) {
                if (ui.ready && rgb_visible() && ui.page == 0 && !ui.close_pending && IsWindowVisible(h) &&
                    !IsIconic(h) && !ui.busy() && !ui.edits.pending() && !GetCapture() &&
                    GetFocus() != ui.keyboard.brightness_value) {
                    ui.brightness_pending = true;
                    sync_settings();
                }
                return 0;
            }
            if (w == COOLING_TICK) {
                if (!ui.cooling_due)
                    return 0;
                const auto now = GetTickCount64();
                if (now < ui.cooling_due)
                    return 0;
                KillTimer(h, COOLING_TICK);
                ui.cooling_due = 0;
                if (cooling_visible(h)) {
                    if (ui.busy() || ui.edits.pending())
                        arm_cooling(h);
                    else
                        pump_cooling(h);
                }
                return 0;
            }
            if (w == RGB_DEBOUNCE) {
                flush_rgb(h);
                return 0;
            }
            if (w == BATTERY_DEBOUNCE) {
                KillTimer(h, BATTERY_DEBOUNCE);
                if (battery_visible())
                    settings_panel::refresh_battery();
                return 0;
            }
            break;
        case WM_APP + 183:
            if (ui.thermal && ui.thermal_page) {
                ui.thermal->update_hint(thermal_panel::active());
                InvalidateRect(ui.thermal->graph, nullptr, FALSE);
            }
            return 0;
        case WM_NOTIFY: {
            if (!ui.ready || ui.updating || ui.close_pending)
                break;
            auto header = reinterpret_cast<NMHDR *>(l);
            if (header && header->hwndFrom == ui.devices && header->code == TCN_SELCHANGE) {
                int page = TabCtrl_GetCurSel(ui.devices);
                if (page >= 0 && page < 3)
                    show_page(h, 0, page);
                return 0;
            }
            if (header && header->hwndFrom == ui.cooling.modes && header->code == TCN_SELCHANGE) {
                select_cooling_mode(h);
                return 0;
            }
            break;
        }
        case WM_HSCROLL: {
            auto slider = reinterpret_cast<HWND>(l);
            if (slider == ui.cooling.sliders[0] || slider == ui.cooling.sliders[1]) {
                const auto code = LOWORD(w);
                queue_cooling(h, ui.cooling.request_speed(slider, false,
                                                          code == TB_ENDTRACK || code == TB_THUMBPOSITION ||
                                                              code == TB_LINEUP || code == TB_LINEDOWN ||
                                                              code == TB_PAGEUP || code == TB_PAGEDOWN ||
                                                              code == TB_TOP || code == TB_BOTTOM));
                return 0;
            }
            int page = slider_page(slider);
            if (ui.ready && !ui.updating && !ui.close_pending && page >= 0 && IsWindowEnabled(slider)) {
                auto &r = page == 0 ? ui.keyboard : ui.aux[page - 1];
                bool speed = slider == r.speed;
                auto &last = speed ? r.last_speed : r.last_brightness;
                int next = slider_pos(slider);
                if (next != last) {
                    last = next;
                    set_num(speed ? r.speed_value : r.brightness_value, static_cast<unsigned>(next));
                    queue_rgb(h, page, !speed);
                    if (ui.rgb_preview)
                        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
                }
            }
            return 0;
        }
        case WM_DRAWITEM: {
            auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
            int id = static_cast<int>(d.CtlID);
            if (id >= MODULE && id < MODULE + 6) {
                draw_module(d);
                return TRUE;
            }
            if (ui.hotkeys.draw(d))
                return TRUE;
            if (id == TIMER_SWITCH) {
                draw_timer(d);
                return TRUE;
            }
            if (id == RGB_POWER) {
                gdi_engine::paint_host_toggle(d, !ui.saved.muted);
                return TRUE;
            }
            if (id == RGB_PREVIEW) {
                draw_rgb_preview(d);
                return TRUE;
            }
            if (id >= PICK_ZONE && id < PICK_ZONE + 4) {
                draw_color(d, ui.zone_color[id - PICK_ZONE]);
                return TRUE;
            }
            if (id >= PICK_AUX && id < PICK_AUX + 2) {
                draw_color(d, ui.aux[id - PICK_AUX].color);
                return TRUE;
            }
            break;
        }

        case WM_CLOSE:
            if (ui.close_pending)
                return 0;
            {
                auto focused = GetFocus();
                try {
                    commit_number(h, focused);
                    commit_color(h, focused, true);
                    queue_cooling(h, ui.cooling.request_speed(focused, true, true));
                } catch (...) { /* Invalid or unscheduled input must not prevent dismissal. */
                }
                close_picker(h, false, false);
            }
            KillTimer(h, BRIGHTNESS_TICK);
            ui.close_pending = true;
            ui.controls.show(false);
            ui.hotkeys.close();
            stop_cooling(h);
            settings_panel::begin_close();
            stop_battery_events(h);
            KillTimer(h, RGB_DEBOUNCE);
            EnableWindow(h, FALSE);
            ShowWindow(h, SW_HIDE);
            finish_close(h);
            return 0;
        case WM_SETTINGCHANGE:
            // El tema cambió desde Windows.
            if (ui.ready && !ui.close_pending && l &&
                wcscmp(reinterpret_cast<const wchar_t *>(l), L"ImmersiveColorSet") == 0) {
                if (auto dark = windows_theme::read_dark())
                    apply_theme(h, *dark);
            }
            break;
        case WM_COMMAND: {
            int id = LOWORD(w);
            auto code = HIWORD(w);
            auto source = reinterpret_cast<HWND>(l);
            if (!ui.ready || ui.updating || ui.close_pending)
                return 0;

            if (id == 900 && code == BN_CLICKED) {
                apply_theme(h, !ui.dark);
                if (!windows_theme::write(ui.dark))
                    ui_status::show(h, L"No se pudo cambiar el tema de Windows");
                return 0;
            }
            if (id == 901 && code == BN_CLICKED) {
                credits_panel::show(ui.header.button(1));
                return 0;
            }
            if (id == RGB_POWER && code == BN_CLICKED) {
                toggle_rgb_power(h);
                return 0;
            }
            if ((id == settings_panel::prefs_export_id || id == settings_panel::prefs_import_id) &&
                code == BN_CLICKED) {
                transfer_preferences(h, id == settings_panel::prefs_import_id);
                return 0;
            }
            if (id == settings_panel::prefs_first_id && code == BN_CLICKED) {
                general_preferences(h);
                return 0;
            }
            if (ui.hotkeys.command(id, code))
                return 0;
            if (code == EN_KILLFOCUS) {
                if (ui.cooling.index(source) >= 0) {
                    queue_cooling(h, ui.cooling.request_speed(source, true, true));
                    return 0;
                }
                if (numeric_page(source) >= 0)
                    commit_number(h, source);
                else
                    commit_color(h, source, true);
                return 0;
            }
            if (code == EN_CHANGE) {
                commit_color(h, source, false);
                return 0;
            }
            if (id >= 200 && id <= 202 && code == CBN_SELCHANGE) {
                close_picker(h);
                switch_mode(id - 200);
                page_display();
                queue_rgb(h, id - 200);
                return 0;
            }
            if (code == CBN_SELCHANGE && source == ui.keyboard.direction) {
                queue_rgb(h, 0);
                return 0;
            }
            if (code == BN_CLICKED) {
                if (id >= cooling_panel::auto_id && id < cooling_panel::auto_id + 2 &&
                    source == ui.cooling.autos[id - cooling_panel::auto_id]) {
                    queue_cooling(h, ui.cooling.request_auto(id - cooling_panel::auto_id));
                    return 0;
                }
                if (id >= MODULE && id < MODULE + 6) {
                    int module = id - MODULE;
                    show_page(h, module, ui.page);
                    return 0;
                }
                if (id >= PICK_ZONE && id < PICK_ZONE + 4) {
                    choose_color(h, ui.zone_color[id - PICK_ZONE]);
                    return 0;
                }
                if (id >= PICK_AUX && id < PICK_AUX + 2) {
                    choose_color(h, ui.aux[id - PICK_AUX].color);
                    return 0;
                }
            }
            if (id == TIMER_SWITCH && code == BN_CLICKED && source == ui.timer && ui.hardware_page &&
                !ui.busy()) {
                if (auto requested = rgb::timer_switch_request(ui.timer_state, false))
                    start_timer(h, requested);
                return 0;
            }
            break;
        }
        case WM_DESTROY:
            KillTimer(h, HEADER_CLOCK_TICK);
            KillTimer(h, HEADER_NOTICE_TICK);
            KillTimer(h, BRIGHTNESS_TICK);
            ui.controls.show(false);
            ui.hotkeys.close();
            stop_cooling(h);
            ui.ready = false;
            ui.close_pending = true;
            stop_battery_events(h);
            KillTimer(h, RGB_DEBOUNCE);
            PostQuitMessage(0);
            return 0;
        }
    } catch (const std::exception &) {
        if (msg == WM_CREATE)
            return -1;
        if (ui.close_pending) {
            DestroyWindow(h);
            return 0;
        }
        ui_status::show(h, L"No se pudo completar la operación");
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

int gui(HINSTANCE inst) {
    LARGE_INTEGER startup_begin{}, startup_freq{};
    QueryPerformanceCounter(&startup_begin);
    QueryPerformanceFrequency(&startup_freq);
    Handle gate{CreateMutexW(nullptr, FALSE, predator_ipc::gui_gate)};
    if (!gate.h)
        throw std::runtime_error("Cannot create instance gate");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (auto h = FindWindowW(predator_ipc::gui_window, nullptr))
            PostMessageW(h, WM_CLOSE, 0, 0);
        return 0;
    }
    ui.dpi = static_cast<int>(GetDpiForSystem());
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = predator_ipc::gui_window;
    if (!RegisterClassW(&wc))
        throw std::runtime_error("RegisterClass failed");
    RECT rect{0, 0, px(settings::layout::width), px(settings::layout::rgb_height)};
    DWORD style = WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&rect, style, FALSE, WS_EX_TOOLWINDOW | WS_EX_TOPMOST);
    HWND h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, L"PredatorNative", style,
                             CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
                             nullptr, nullptr, inst, nullptr);
    if (!h) {
        if (ui.worker.joinable())
            ui.worker.join();
        settings_panel::join();
        ui.hotkeys.join_for_shutdown();
        if (ui.font)
            DeleteObject(ui.font);
        if (ui.heading)
            DeleteObject(ui.heading);
        if (ui.help)
            DeleteObject(ui.help);
        if (ui.value_font)
            DeleteObject(ui.value_font);
        if (ui.battery_font)
            DeleteObject(ui.battery_font);
        if (ui.header_icon)
            DestroyIcon(ui.header_icon);
        return 2;
    }
    gdi_engine::apply_window_frame(h, ui.dark);
    fit_window(h);
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);
    {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        if (startup_freq.QuadPart) {
            wchar_t msg[128]{};
            swprintf_s(msg, L"PredatorNative: first paint %.1f ms\n",
                       1000.0 * (now.QuadPart - startup_begin.QuadPart) / startup_freq.QuadPart);
            OutputDebugStringW(msg);
        }
    }
    queue_visible_refresh(h);
    const bool activated = predator::restore_window(h);
    if (activated) {
        SetActiveWindow(h);
        ui.activation_armed = true;
    }
    MSG m{};
    int exit_code = 0;
    // Wait for either a native thread to finish or a window message. No polling
    // and no posted completion; results are read only after join.
    for (;;) {
        HANDLE handles[3]{};
        int kinds[3]{};
        DWORD count = 0;
        if (ui.worker.joinable()) {
            handles[count] = ui.worker.native_handle();
            kinds[count++] = 0;
        }
        if (auto worker = settings_panel::worker_handle()) {
            handles[count] = worker;
            kinds[count++] = 1;
        }
        if (auto worker = ui.hotkeys.worker_handle()) {
            handles[count] = worker;
            kinds[count++] = 2;
        }
        auto wait = MsgWaitForMultipleObjectsEx(count, handles, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wait >= WAIT_OBJECT_0 && wait < WAIT_OBJECT_0 + count) {
            try {
                const int kind = kinds[wait - WAIT_OBJECT_0];
                if (kind == 0)
                    finish_work(h);
                else {
                    if (kind == 1)
                        settings_panel::finish();
                    else
                        ui.hotkeys.done();
                    timer_display();
                    if (ui.close_pending)
                        finish_close(h);
                    else {
                        sync_settings();
                        arm_rgb(h);
                        if (ui.cooling_pending && !ui.busy())
                            pump_cooling(h);
                        else
                            arm_cooling(h);
                    }
                }
            } catch (const std::exception &) {
                if (ui.close_pending) {
                    DestroyWindow(h);
                    exit_code = 2;
                    break;
                }
                ui_status::show(h, L"No se pudo completar la operación");
            }
            continue;
        }
        if (wait != WAIT_OBJECT_0 + count) {
            exit_code = 2;
            break;
        }
        if (!PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
            continue;

        if ((m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) ||
            (m.message == WM_SYSKEYDOWN && m.wParam == VK_F4 && (m.lParam & (1L << 29)))) {
            PostMessageW(h, WM_CLOSE, 0, 0);
            continue;
        }
        if (m.message == WM_QUIT) {
            exit_code = static_cast<int>(m.wParam);
            break;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && ui.cooling.index(m.hwnd) >= 0) {
            queue_cooling(h, ui.cooling.request_speed(m.hwnd, true, true));
            continue;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN &&
            (numeric_page(m.hwnd) >= 0 || color_index(m.hwnd) >= 0)) {
            try {
                if (numeric_page(m.hwnd) >= 0)
                    commit_number(h, m.hwnd);
                else
                    commit_color(h, m.hwnd, true);
            } catch (const std::exception &) {
                ui_status::show(h, L"No se pudo completar la operación");
            }
            continue;
        }
        const auto previous_focus = GetFocus();
        gdi_engine::update_focus_input(m);
        if (!(ui.picker.hwnd() && IsDialogMessageW(ui.picker.hwnd(), &m)) && !IsDialogMessageW(h, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        // Tab navigation must reveal a focused control in the scrolled System panel.
        if (ui.ready && ui.hardware_page && ui.system_content > ui.system_viewport &&
            previous_focus != GetFocus()) {
            auto focus = GetFocus(), panel = settings_panel::window();
            if (focus && panel && IsChild(panel, focus)) {
                RECT r{};
                GetWindowRect(focus, &r);
                MapWindowPoints(HWND_DESKTOP, h, reinterpret_cast<POINT *>(&r), 2);
                RECT c{};
                GetClientRect(h, &c);
                if (r.top < px(settings::layout::panel_top))
                    scroll_system(h, ui.system_scroll + r.top - px(settings::layout::panel_top));
                else if (r.bottom > c.bottom)
                    scroll_system(h, ui.system_scroll + r.bottom - c.bottom);
            }
        }
    }
    if (ui.worker.joinable())
        ui.worker.join();
    settings_panel::join();
    ui.hotkeys.join_for_shutdown();
    if (IsWindow(h))
        DestroyWindow(h);
    ui.controls.flush_tasks();
    if (ui.font)
        DeleteObject(ui.font);
    if (ui.heading)
        DeleteObject(ui.heading);
    if (ui.help)
        DeleteObject(ui.help);
    if (ui.value_font)
        DeleteObject(ui.value_font);
    if (ui.battery_font)
        DeleteObject(ui.battery_font);
    if (ui.header_icon)
        DestroyIcon(ui.header_icon);
    return exit_code;
}
}

// Dispatch only the supported execution modes.
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    try {
        int argc = 0;
        auto args = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!args)
            return 2;
        std::wstring mode = argc == 2 ? args[1] : L"";
        bool valid = argc == 1 || (argc == 2 && (mode == L"--restore" || mode == L"--restore-unlock" ||
                                                 mode == L"--thermal" || mode == L"--hotkeys"));
        LocalFree(args);
        if (!valid)
            return 2;
        SetProcessDPIAware();
        // Joins every Core thread and cancels subscriptions on all exit paths.
        predator::wmi::ShutdownGuard wmi_core;
        if (mode == L"--hotkeys")
            return hotkeys_host::run(inst);
        if (mode == L"--restore")
            return restore();
        if (mode == L"--restore-unlock")
            return restore_after_unlock();
        if (mode == L"--thermal")
            return thermal_runtime::run(inst);
        INITCOMMONCONTROLSEX icc{sizeof(icc),
                                 ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_UPDOWN_CLASS};
        InitCommonControlsEx(&icc);
        return gui(inst);
    } catch (...) {
        return 2;
    }
}
