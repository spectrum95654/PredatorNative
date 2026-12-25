#pragma once
#include <windows.h>
#include <commctrl.h>
#include <array>
#include <string>
#include <optional>
#include <stdexcept>
#include "dark_ui.hpp"
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/cooling_builder.hpp>
#endif
#include "history_graph.hpp"
#include "ui_status.hpp"
#include "cooling_model.hpp"
#include "settings_model.hpp"
#include "preferences_store.hpp"
#include "predator/fans.hpp"
#include "predator/sensors.hpp"

namespace cooling_panel {
inline constexpr int mode_id = 710, cpu_id = 720, gpu_id = 721, cpu_edit_id = 722, gpu_edit_id = 723,
                     auto_id = 724, range_id = 726;

struct Panel {
    HWND panel{}, modes{}, range{};
    std::array<HWND, 4> mode_buttons{};
    int mode_selection = -1;
    temperature_history::History history;
    std::array<HWND, 2> rpms{}, rpm_labels{}, sliders{}, edits{}, labels{}, autos{}, auto_labels{};
    int dpi = 96, viewport = 0;
    HFONT font{};
    bool shown = false, updating = false, blocked = true, thermal_view = false;
    std::optional<predator::FansState> state;
    unsigned cpu = 100, gpu = 100;
    predator::cooling::Preferences remembered{};

    int px(int n) const {
        return MulDiv(n, dpi, 96);
    }

    HWND add(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int id = 0) {
        if (lstrcmpiW(cls, L"STATIC") == 0)
            style |= SS_CENTERIMAGE;
        auto c = dark_ui::create_control(
            0, cls, txt, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), panel,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (!c)
            throw std::runtime_error("Cooling control");
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        gdi_engine::attach_native_control(c, cls, style);
        return c;
    }

    void draw_switch(const DRAWITEMSTRUCT &d) {
        const int i = static_cast<int>(d.CtlID) - auto_id;
        gdi_engine::paint_host_toggle(d, state &&
                                             !(predator::cooling::manual_mask(state->behavior) & (1u << i)));
    }

    static constexpr int gap = predator::settings::layout::vertical_gap;
    static constexpr int rpm_top = 30 + gap, manual_top = rpm_top + 24;

    int graph_top() const {
        return rpm_top + (manual() ? 52 : 34) + gap;
    }

    void paint(HWND h) {
        gdi_engine::PaintScope ps(h);
        gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) {
            RECT rc{};
            GetClientRect(h, &rc);
            if (!thermal_view) {
                for (int i = 0; i < 2; ++i) {
                    int x = 16 + 296 * i;
                    dark_ui::rounded(dc,
                                     {px(x), px(rpm_top), px(x + 290), px(rpm_top + (manual() ? 52 : 34))},
                                     px(8), dark_ui::bg, dark_ui::line);
                }
                history_graph::paint(dc,
                                     {px(16), px(graph_top()),
                                      (std::max)(px(17), static_cast<int>(rc.right) - px(16)),
                                      (std::max)(px(graph_top() + 1), static_cast<int>(rc.bottom) - px(gap))},
                                     font, history, dpi, 42);
            }
        });
    }

    void update_history_hint() {
        if (!shown || thermal_view)
            return;
        auto text = L"Historial de temperaturas · " + history_graph::range_label(history.range);
        ui_status::context(panel, text.c_str());
    }

    void redraw_history() {
        if (panel && !thermal_view) {
            RECT r{};
            GetClientRect(panel, &r);
            r.left = px(16);
            r.top = px(graph_top());
            r.right = (std::max)(r.left + 1, r.right - px(16));
            r.bottom = (std::max)(r.top + 1, r.bottom - px(gap));
            InvalidateRect(panel, &r, FALSE);
        }
    }

    void record(predator::SensorChannel channel, std::optional<uint16_t> v, uint64_t tick) {
        int i = channel == predator::SensorChannel::CpuTemperature      ? 0
                : channel == predator::SensorChannel::GpuTemperature    ? 1
                : channel == predator::SensorChannel::SystemTemperature ? 2
                                                                        : -1;
        if (i >= 0) {
            history.add(static_cast<unsigned>(i), tick, v.value_or(0));
            redraw_history();
        } else if (channel == predator::SensorChannel::CpuRpm || channel == predator::SensorChannel::GpuRpm)
            set_rpm(channel == predator::SensorChannel::GpuRpm ? 1 : 0, v);
    }

    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_NCCREATE) {
            auto c = reinterpret_cast<CREATESTRUCTW *>(l);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(c->lpCreateParams));
        }
        auto self = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
        switch (msg) {
        case WM_PAINT:
            if (self) {
                self->paint(h);
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);
        case WM_SIZE:
            if (self)
                InvalidateRect(h, nullptr, FALSE);
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            return dark_ui::colors(msg, w, l);
        case WM_DRAWITEM:
            if (self) {
                auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
                if (d.CtlID == range_id) {
                    history_graph::draw_menu_button(d);
                    return TRUE;
                }
                if (d.CtlID >= auto_id && d.CtlID < auto_id + 2) {
                    self->draw_switch(d);
                    return TRUE;
                }
            }
            break;
        case WM_COMMAND:
            if (self && LOWORD(w) >= mode_id && LOWORD(w) < mode_id + 4 && HIWORD(w) == BN_CLICKED) {
                if (self->updating || (!self->thermal_view && self->blocked))
                    return 0;
                const int i = LOWORD(w) - mode_id;
                if (i == self->mode_selection)
                    return 0;
                self->mode_selection = i;
                NMHDR n{self->modes, mode_id, TCN_SELCHANGE};
                SendMessageW(GetParent(h), WM_NOTIFY, mode_id, reinterpret_cast<LPARAM>(&n));
                return 0;
            }
            if (self && LOWORD(w) == range_id && HIWORD(w) == BN_CLICKED) {
                if (history_graph::show_menu(self->range, self->history)) {
                    self->update_history_hint();
                    self->redraw_history();
                    SendMessageW(GetParent(h), WM_APP + 183, 0, 0);
                }
                return 0;
            }
            return SendMessageW(GetParent(h), msg, w, l);
        case WM_NOTIFY:
        case WM_HSCROLL:
            return SendMessageW(GetParent(h), msg, w, l);
        }
        return DefWindowProcW(h, msg, w, l);
    }

    void create(HWND p, HFONT f, HFONT values, HFONT help, int d, int top) {
        font = f;
        dpi = d;
        WNDCLASSW wc{};
        wc.lpfnWndProc = proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hbrBackground = nullptr;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"PredatorSettings.CoolingPanel";
        if (!RegisterClassW(&wc))
            throw std::runtime_error("Cooling class");
        panel = CreateWindowExW(
            WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0,
            px(top), px(predator::settings::layout::width), px(height()), p, nullptr, wc.hInstance, this);
        if (!panel)
            throw std::runtime_error("Cooling panel");
#ifdef PREDATOR_NEXUS_SHARED
        nexus::ui::build_cooling(*this,values);
#else
        const wchar_t *mode_names[] = {L"Automático", L"Máximo", L"Personalizado", L"Térmico"};
        for (int i = 0; i < 4; ++i) {
            auto c = mode_buttons[i] =
                gdi_engine::create_action_button(panel, mode_id + i, mode_names[i], mode_presentation(i));
            if (!c)
                throw std::runtime_error("Cooling mode");
            gdi_engine::place(c, px(16 + 137 * i), px(0), px(131), px(30));
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }
        modes = mode_buttons[0];
        for (int i = 0; i < 2; ++i) {
            int x = 26 + 296 * i;
            rpm_labels[i] = add(L"STATIC", i ? L"GPU" : L"CPU", 0, x, rpm_top + 2, 55, 30);
            rpms[i] = add(L"STATIC", L"— RPM", SS_RIGHT, x + 63, rpm_top + 2, 205, 30);
            SendMessageW(rpms[i], WM_SETFONT, reinterpret_cast<WPARAM>(values), TRUE);
            sliders[i] =
                add(TRACKBAR_CLASSW, L"", TBS_NOTICKS | WS_TABSTOP, x, manual_top, 117, 24, cpu_id + i);
            SendMessageW(sliders[i], TBM_SETRANGEMIN, FALSE, 0);
            SendMessageW(sliders[i], TBM_SETRANGEMAX, TRUE, 100);
            SendMessageW(sliders[i], TBM_SETPAGESIZE, 0, 1);
            edits[i] = add(L"EDIT", L"100", ES_NUMBER | ES_CENTER | WS_TABSTOP, x + 120, manual_top, 42, 24,
                           cpu_edit_id + i);
            SendMessageW(edits[i], EM_SETLIMITTEXT, 3, 0);
            labels[i] = add(L"STATIC", L"%", 0, x + 165, manual_top, 15, 24);
            auto_labels[i] = add(L"STATIC", L"AUTO", 0, x + 185, manual_top, 43, 24);
            autos[i] = add(L"BUTTON", i ? L"GPU automático" : L"CPU automático", BS_OWNERDRAW | WS_TABSTOP,
                           x + 228, manual_top + 2, 40, 20, auto_id + i);
        }
        range = add(L"BUTTON", L"Intervalo del historial y cierre", BS_OWNERDRAW | WS_TABSTOP, 566, 0, 36, 30,
                    range_id);
#endif
        (void)help;
        sync();
    }

    bool manual() const {
        return state && predator::cooling::mode(state->behavior) == predator::cooling::Mode::Manual;
    }

    bool manual_values() const {
        return manual() && predator::cooling::percent(state->cpu_percent) &&
               predator::cooling::percent(state->gpu_percent);
    }

    bool channel_manual(int i) const {
        return manual_values() && (predator::cooling::manual_mask(state->behavior) & (1u << i));
    }

    static constexpr int mode_height = predator::settings::layout::thermal_mode_height;

    int height() const {
        return predator::settings::layout::cooling_height;
    }

    void resize_viewport(int h, int width = 0) {
        viewport = (std::max)(1, h);
        if (panel) {
            RECT rc{};
            GetClientRect(panel, &rc);
            const int actual = thermal_view ? px(mode_height) : viewport;
            if (width <= 0)
                width = static_cast<int>(rc.right);
            if (rc.bottom != actual || rc.right != width) {
                SetWindowPos(panel, nullptr, 0, 0, width, actual, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
                InvalidateRect(panel, nullptr, FALSE);
            }
        }
    }

    void set_thermal(bool on) {
        if (!panel || thermal_view == on)
            return;
        thermal_view = on;
        for (HWND c = GetWindow(panel, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
            if (c != range && std::find(mode_buttons.begin(), mode_buttons.end(), c) == mode_buttons.end())
                ShowWindow(c, on ? SW_HIDE : SW_SHOW);
        sync();
    }

    gdi_engine::ActionPresentation mode_presentation(int i) const {
        gdi_engine::ActionPresentation p;
        const gdi_engine::ActionIconPainter painters[] = {
            gdi_engine::predator_action_icon<dark_ui::PG::CoolingAuto>,
            gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelSpeed>,
            gdi_engine::predator_action_icon<dark_ui::PG::CoolingManual>,
            gdi_engine::predator_action_icon<dark_ui::PG::CoolingThermal>};
        p.painter = painters[i];
        p.layout.icon_size = 20;
        p.layout.gap = 6;
        p.layout.padding = 4;
        p.selected = i == mode_selection;
        return p;
    }

    int selected_mode() const noexcept {
        return mode_selection;
    }

    void select_mode() {
        auto m = state ? predator::cooling::mode(state->behavior) : std::nullopt;
        mode_selection = thermal_view ? 3 : m ? static_cast<int>(*m) : -1;
        for (int i = 0; i < 4; ++i)
            if (mode_buttons[i])
                gdi_engine::set_action_presentation(mode_buttons[i], mode_presentation(i));
    }

    void show(bool b) {
        if (b == shown)
            return;
        if (b) {
            try {
                remembered = preferences_store::load().cooling;
            } catch (...) {}
        }
        shown = b;
        if (panel) {
            ShowWindow(panel, b ? SW_SHOW : SW_HIDE);
            if (b)
                update_history_hint();
        }
    }

    void enable(bool b) {
        blocked = b;
        auto set_enabled = [](HWND h, bool v) {
            if ((IsWindowEnabled(h) != FALSE) != v)
                EnableWindow(h, v);
        };
        for (auto c : mode_buttons)
            set_enabled(c, thermal_view || !blocked);
        for (int i = 0; i < 2; ++i) {
            set_enabled(sliders[i], !blocked && channel_manual(i));
            set_enabled(edits[i], !blocked && channel_manual(i));
            set_enabled(autos[i], !blocked && manual_values());
        }
    }

    void sync() {
        if (!panel)
            return;
        updating = true;
        RECT rc{};
        GetClientRect(panel, &rc);
        const int actual = thermal_view ? px(mode_height) : (viewport > 0 ? viewport : px(height()));
        if (rc.bottom != actual)
            SetWindowPos(panel, nullptr, 0, 0, rc.right, actual, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        update_history_hint();
        select_mode();
        for (int i = 0; i < 2; ++i) {
            const auto v = i ? gpu : cpu;
            SetWindowPos(rpm_labels[i], nullptr, px(26 + 296 * i), px(rpm_top + 2), px(55),
                         px(manual() ? 22 : 30), SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowPos(rpms[i], nullptr, px(89 + 296 * i), px(rpm_top + 2), px(205), px(manual() ? 22 : 30),
                         SWP_NOZORDER | SWP_NOACTIVATE);
            SendMessageW(sliders[i], TBM_SETPOS, TRUE, v);
            SetWindowTextW(edits[i], manual() && !manual_values() ? L"—" : std::to_wstring(v).c_str());
            for (auto c : {labels[i], sliders[i], edits[i], autos[i], auto_labels[i]})
                ShowWindow(c, !thermal_view && manual() ? SW_SHOW : SW_HIDE);
        }
        enable(blocked);
        for (auto a : autos)
            InvalidateRect(a, nullptr, FALSE);
        InvalidateRect(panel, nullptr, TRUE);
        updating = false;
    }

    void observe(std::optional<predator::FansState> s, bool force = false) {
        const bool same =
            (!s && !state) || (s && state && s->behavior == state->behavior &&
                               s->cpu_percent == state->cpu_percent && s->gpu_percent == state->gpu_percent);
        if (same && !force)
            return;
        state = s;
        if (s) {
            if (predator::cooling::percent(s->cpu_percent))
                cpu = s->cpu_percent;
            if (predator::cooling::percent(s->gpu_percent))
                gpu = s->gpu_percent;
        }
        sync();
    }

    void accepted(predator::cooling::Request r) {
        remembered = predator::cooling::remember(remembered, r);
    }

    void set_rpm(int i, std::optional<uint16_t> rpm) {
        auto text = rpm ? std::to_wstring(*rpm) + L" RPM" : L"— RPM";
        wchar_t old[64]{};
        GetWindowTextW(rpms[i], old, 64);
        if (text != old)
            SetWindowTextW(rpms[i], text.c_str());
    }

    void clear_rpms() {
        set_rpm(0, {});
        set_rpm(1, {});
    }

    std::optional<predator::cooling::Request> request_mode() {
        if (updating || blocked || !shown || thermal_view)
            return {};
        int i = selected_mode();
        if (i < 0 || i > 2)
            return {};
        auto m = static_cast<predator::cooling::Mode>(i);
        if ((!state || !predator::cooling::recognized(state->behavior)) &&
            m != predator::cooling::Mode::Auto) {
            sync();
            return {};
        }
        if (state && predator::cooling::mode(state->behavior) == m) {
            sync();
            return {};
        }
        return request_for(m, state && predator::cooling::recognized(state->behavior)
                                  ? static_cast<unsigned>(state->behavior)
                                  : 0u);
    }

    predator::cooling::Request request_for(predator::cooling::Mode m, unsigned expected) const {
        return {m, remembered.cpu, remembered.gpu, -1, remembered.mask, expected};
    }

    std::optional<predator::cooling::Request> request_auto(int i) {
        if (updating || blocked || !shown || !manual_values() || i < 0 || i > 1)
            return {};
        auto mask = predator::cooling::manual_mask(state->behavior) ^ (1u << i);
        return predator::cooling::Request{
            mask ? predator::cooling::Mode::Manual : predator::cooling::Mode::Auto,
            (mask & 1) && !(predator::cooling::manual_mask(state->behavior) & 1) ? remembered.cpu : cpu,
            (mask & 2) && !(predator::cooling::manual_mask(state->behavior) & 2) ? remembered.gpu : gpu,
            -1,
            mask,
            state->behavior};
    }

    int index(HWND h) const {
        if (!h)
            return -1;
        for (int i = 0; i < 2; ++i)
            if (h == edits[i])
                return i;
        return -1;
    }

    std::optional<predator::cooling::Request> request_speed(HWND h, bool edit, bool commit) {
        if (updating || blocked || !shown || !manual_values())
            return {};
        int i = -1;
        for (int j = 0; j < 2; ++j)
            if (h == (edit ? edits[j] : sliders[j]))
                i = j;
        if (i < 0 || !channel_manual(i))
            return {};
        unsigned v = 0;
        auto old = i ? gpu : cpu;
        if (edit) {
            wchar_t str[8]{};
            GetWindowTextW(h, str, 8);
            if (!*str) {
                sync();
                return {};
            }
            for (auto c = str; *c; ++c) {
                if (*c < L'0' || *c > L'9') {
                    sync();
                    return {};
                }
                v = v * 10 + (*c - L'0');
            }
        } else
            v = static_cast<unsigned>(SendMessageW(h, TBM_GETPOS, 0, 0));
        if (!predator::cooling::percent(v)) {
            sync();
            return {};
        }
        if (!commit) {
            SetWindowTextW(edits[i], std::to_wstring(v).c_str());
            return {};
        }
        if (v == old)
            return {};
        return predator::cooling::Request{predator::cooling::Mode::Manual,
                                          i ? cpu : v,
                                          i ? v : gpu,
                                          i,
                                          predator::cooling::manual_mask(state->behavior),
                                          state->behavior};
    }
};
}
