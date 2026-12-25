#pragma once
#include <windows.h>
#include <windowsx.h>
#include <array>
#include <string>
#include <cstdlib>
#include <memory>
#include <chrono>
#include <vector>
#include "thermal_model.hpp"
#include "thermal_runtime.hpp"
#include "preferences_store.hpp"
#include "dark_ui.hpp"
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/cards.hpp>
#include <nexus/ui/thermal_builder.hpp>
#endif
#include <GDICurve.hpp>
#include <GDIPopup.hpp>
#include "history_graph.hpp"
#include "settings_model.hpp"
#include "../common/ipc_names.hpp"

namespace thermal_panel {
// Presence means exclusive control. No handle or polling is retained by the GUI.
inline bool active() noexcept {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, predator_ipc::thermal_gate);
    if (h) {
        CloseHandle(h);
        return true;
    }
    return GetLastError() != ERROR_FILE_NOT_FOUND;
}

struct Panel {
    HWND panel{}, graph{}, slot{}, name{}, minutes{}, quant{}, hysteresis{}, channel_cpu{}, channel_gpu{},
        profile_label{}, gear{}, cpu_auto{}, gpu_auto{}, toggle{}, save{}, view_curve{}, view_history{},
        edit_label{}, hint_control{};
    temperature_history::History *history = nullptr;
    bool history_view = false, monitor_armed = false, monitor_discard = false;
    uint64_t last_stamp = 0;
    HFONT font{}, heading{}, help{};
    int dpi = 96, viewport = 0;
    bool updating = false, starting = false, expanded = false, gpu_selected = false;
    std::vector<HWND> options;
    thermal_model::Settings draft{};
    thermal_model::Telemetry readings{};
    predator::wmi::Task monitor;
    std::shared_ptr<thermal_model::Telemetry> monitor_result;
    uint64_t next_monitor = 0;
    static constexpr UINT_PTR monitor_timer = 749;

    int px(int n) const {
        return MulDiv(n, dpi, 96);
    }

    static constexpr int base_height = predator::settings::layout::thermal_base_height;

    int graph_top() const {
        return predator::settings::layout::thermal_graph_top(expanded);
    }

    int graph_height() const {
        return predator::settings::layout::thermal_graph_height(expanded);
    }

    void update_hint(bool running) {
        if (!panel || !IsWindowVisible(panel))
            return;
        std::wstring text = history_view ? (L"Historial de temperaturas · " +
                                            history_graph::range_label(history ? history->range : 300))
                                         : (running ? L"Control térmico activo · Detener para editar"
                                                    : L"2 clics: añadir · Der.: borrar · Arrastrar");
        ui_status::context(panel, text.c_str());
    }

    void update_view() {
        ShowWindow(channel_cpu, history_view ? SW_HIDE : SW_SHOW);
        ShowWindow(channel_gpu, history_view ? SW_HIDE : SW_SHOW);
        ShowWindow(edit_label, history_view ? SW_HIDE : SW_SHOW);
        update_hint(active());
        InvalidateRect(view_curve, nullptr, FALSE);
        InvalidateRect(view_history, nullptr, FALSE);
        gdi_engine::set_curve_editor_alternate(graph, history_view && history ? paint_history : nullptr,
                                               this);
    }

    void layout_options() {
        if (!panel)
            return;
        for (auto c : options)
            ShowWindow(c, expanded ? SW_SHOW : SW_HIDE);
        ShowWindow(name, SW_HIDE);
        RECT client{};
        GetClientRect(panel, &client);
        SetWindowPos(
            graph, nullptr, px(16), px(graph_top()), (std::max)(1, static_cast<int>(client.right) - px(32)),
            predator::settings::layout::graph_extent(static_cast<int>(client.bottom), px(graph_top()),
                                                     px(predator::settings::layout::vertical_gap)),
            SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(graph, nullptr, FALSE);
        InvalidateRect(gear, nullptr, FALSE);
    }

    void resize_viewport(int h, int width = 0) {
        if (!panel)
            return;
        viewport = (std::max)(1, h);
        RECT rc{};
        GetClientRect(panel, &rc);
        if (width <= 0)
            width = static_cast<int>(rc.right);
        if (rc.bottom != viewport || rc.right != width) {
            SetWindowPos(panel, nullptr, 0, 0, width, viewport, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            layout_options();
        }
    }

    int height() const {
        return base_height + predator::settings::layout::thermal_status_height;
    }

    std::wstring last_status;

    void status_text(const wchar_t *value) {
        if (last_status == value)
            return;
        last_status = value;
        if (panel && IsWindowVisible(panel))
            ui_status::show(panel, value);
    }

    static constexpr int slot_id = 740, name_id = 741, interval_id = 742, channel_id = 743, save_id = 744,
                         toggle_id = 745, quant_id = 746, hyst_id = 747, cpu_auto_id = 748, gpu_auto_id = 750,
                         gear_id = 751, gpu_channel_id = 752, view_curve_id = 753, view_history_id = 754,
                         graph_id = 755;

    HWND add(const wchar_t *cls, const wchar_t *label, DWORD style, int x, int y, int w, int h, int id = 0) {
        if (lstrcmpiW(cls, L"STATIC") == 0)
            style |= SS_CENTERIMAGE;
        auto c = dark_ui::create_control(
            0, cls, label, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), panel,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (!c)
            throw std::runtime_error("Thermal control");
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        gdi_engine::attach_native_control(c, cls, style);
        return c;
    }

    int text_width(const wchar_t *t) const {
        HDC dc = GetDC(panel);
        if (!dc)
            return 80;
        auto old = SelectObject(dc, font);
        SIZE z{};
        GetTextExtentPoint32W(dc, t, lstrlenW(t), &z);
        SelectObject(dc, old);
        ReleaseDC(panel, dc);
        return MulDiv(z.cx, 96, dpi) + 1;
    }

    static std::wstring wide(const std::string &s) {
        if (s.empty())
            return {};
        int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()),
                                    nullptr, 0);
        if (!n)
            throw std::runtime_error("UTF-8 profile name");
        std::wstring out(n, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), out.data(),
                            n);
        return out;
    }

    static std::string utf8(HWND h) {
        wchar_t s[33]{};
        int n = GetWindowTextW(h, s, 33);
        if (!n)
            throw std::runtime_error("Empty profile name");
        int len = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s, n, nullptr, 0, nullptr, nullptr);
        if (!len)
            throw std::runtime_error("Invalid profile name");
        std::string out(len, '\0');
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s, n, out.data(), len, nullptr, nullptr);
        return out;
    }

    thermal_model::Profile &profile() {
        return draft.slots[draft.selected];
    }

    static void append(HWND h, const std::wstring &s) {
        SendMessageW(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s.c_str()));
    }

    void collect() {
        auto p = profile();
        auto v = SendMessageW(minutes, CB_GETCURSEL, 0, 0), q = SendMessageW(quant, CB_GETCURSEL, 0, 0),
             h = SendMessageW(hysteresis, CB_GETCURSEL, 0, 0);
        if (v < 0 || v >= static_cast<LRESULT>(thermal_model::intervals.size()) || q < 0 || q >= 4 || h < 0 ||
            h >= 5)
            throw std::runtime_error("Thermal options");
        p.seconds = thermal_model::intervals[v];
        p.quant = thermal_model::quantizers[q];
        p.hysteresis = static_cast<unsigned>(h + 1);
        if (!thermal_model::valid(p))
            throw std::runtime_error("Thermal profile");
        profile() = std::move(p);
    }

    void sync() {
        updating = true;
        SendMessageW(slot, CB_RESETCONTENT, 0, 0);
        for (unsigned i = 0; i < draft.slots.size(); ++i)
            append(slot, std::to_wstring(i + 1) + L". " + wide(draft.slots[i].name));
        SendMessageW(slot, CB_SETCURSEL, draft.selected, 0);
        SendMessageW(
            minutes, CB_SETCURSEL,
            std::find(thermal_model::intervals.begin(), thermal_model::intervals.end(), profile().seconds) -
                thermal_model::intervals.begin(),
            0);
        SendMessageW(
            quant, CB_SETCURSEL,
            std::find(thermal_model::quantizers.begin(), thermal_model::quantizers.end(), profile().quant) -
                thermal_model::quantizers.begin(),
            0);
        SendMessageW(hysteresis, CB_SETCURSEL, profile().hysteresis - 1, 0);
        InvalidateRect(cpu_auto, nullptr, FALSE);
        InvalidateRect(gpu_auto, nullptr, FALSE);
        SetWindowTextW(profile_label, (wide(profile().name)).c_str());
        updating = false;
        sync_graph();
    }

    void reload() {
        if (panel && !active() && !starting) {
            draft = preferences_store::load().thermal;
            sync();
        }
    }

    bool visible() const {
        return panel && IsWindowVisible(panel) && !IsIconic(GetParent(panel));
    }

    void update_readings(thermal_model::Telemetry t) {
        if (thermal_model::pack(t) != thermal_model::pack(readings)) {
            readings = t;
            update_markers();
        }
    }

    void record(thermal_model::Telemetry t, uint64_t stamp) {
        if (!history || !stamp || stamp <= last_stamp)
            return;
        last_stamp = stamp;
        history->add(0, stamp, t.cpu);
        history->add(1, stamp, t.gpu);
        history->add(2, stamp, t.system);
        if (history_view)
            InvalidateRect(graph, nullptr, FALSE);
    }

    void tick() {
        if (!visible()) {
            KillTimer(panel, monitor_timer);
            monitor_armed = false;
            return;
        }
        const bool running = active();
        if (monitor.joinable() && monitor.done()) {
            try {
                monitor.join();
                auto t = *monitor_result;
                if (!running && !monitor_discard) {
                    update_readings(t);
                    record(t, GetTickCount64());
                }
                monitor_discard = false;
            } catch (...) {
                if (!running && !monitor_discard) {
                    update_readings({});
                    record({}, GetTickCount64());
                }
                monitor_discard = false;
            }
        }
        if (running) {
            uint64_t stamp = 0;
            auto t = thermal_runtime::current_telemetry(&stamp);
            update_readings(t);
            record(t, stamp);
            if (!stamp && history && history->gap(GetTickCount64()) && history_view)
                InvalidateRect(graph, nullptr, FALSE);
            if (profile().channels == 0)
                thermal_runtime::request_view();
            return;
        }
        if (starting || monitor.joinable() || GetTickCount64() < next_monitor)
            return;
        next_monitor = GetTickCount64() + 2000;
        // OFF: a short, read-only job, never a second reader while the thermal worker owns WMI.
        try {
            monitor_result = std::make_shared<thermal_model::Telemetry>();
            // Captures no panel state, so the panel may be destroyed while it runs.
            monitor = predator::wmi::post(predator::wmi::TaskQueue::Telemetry, [view = panel,
                                                                              result = monitor_result] {
                try {
                    predator::OperationLock lock;
                    if (active() || !IsWindowVisible(view) || IsIconic(GetParent(view)))
                        return;
                    result->cpu = thermal_runtime::optional_temperature(0x101);
                    if (!active() && IsWindowVisible(view) && !IsIconic(GetParent(view)))
                        result->gpu = thermal_runtime::optional_temperature(0xa01);
                    if (!active() && IsWindowVisible(view) && !IsIconic(GetParent(view)))
                        result->system = thermal_runtime::optional_temperature(0x301);
                } catch (...) {}
            });
        } catch (...) {}
    }

    void show(bool on) {
        if (panel) {
            auto parent = GetParent(panel);
            if (on) {
                if (monitor_armed && GetPropW(parent, thermal_runtime::view_name) == panel)
                    return;
                SetPropW(parent, thermal_runtime::view_name, panel);
                refresh_state();
                update_view();
                ShowWindow(panel, SW_SHOW);
                update_hint(active());
                if (!last_status.empty())
                    ui_status::show(panel, last_status.c_str());
                monitor_armed = SetTimer(panel, monitor_timer, 1000, nullptr) != 0;
                if (visible())
                    tick();
            } else {
                if (!monitor_armed && GetPropW(parent, thermal_runtime::view_name) != panel)
                    return;
                KillTimer(panel, monitor_timer);
                monitor_armed = false;
                monitor_discard = monitor.joinable();
                RemovePropW(parent, thermal_runtime::view_name);
                ShowWindow(panel, SW_HIDE);
                if (history)
                    history->gap(GetTickCount64());
                update_readings({});
            }
        }
    }

    void refresh_state() {
        const bool running = active();
        auto code = running ? thermal_runtime::current_status() : 0;
        status_text(running ? (code == 4   ? L"Sin telemetría válida; AUTO temporal."
                               : code == 6 ? L"Control parcial: canal sin telemetría en AUTO."
                               : code == 7 ? L"CPU y GPU en AUTO."
                                           : L"")
                            : L"");
        EnableWindow(toggle, !starting);
        for (auto h : {slot, minutes, quant, hysteresis, save})
            EnableWindow(h, !running && !starting);
        gdi_engine::set_curve_editor_editable(graph, !running && !starting);
        for (auto h : {cpu_auto, gpu_auto}) {
            EnableWindow(h, !starting);
            InvalidateRect(h, nullptr, FALSE);
        }
        SetWindowTextW(toggle, running ? L"Detener" : L"Iniciar");
        gdi_engine::ActionPresentation presentation;
        if (running)
            presentation.painter = gdi_engine::predator_action_icon<dark_ui::PG::ActionStop>;
        else
            presentation.custom_glyph = gdi_engine::Glyph::Play;
        gdi_engine::set_action_presentation(toggle, presentation);
        update_hint(running);
        SetWindowTextW(profile_label, (wide(profile().name)).c_str());
        InvalidateRect(toggle, nullptr, FALSE);
    }

    void state_changed(WPARAM code) {
        starting = false;
        refresh_state();
        if (code == 3)
            status_text(L"AUTO no confirmado. Restablece Automático.");
        else if (code == 2)
            status_text(L"Control detenido o no iniciado. Revisa la comunicación WMI.");
        if (visible())
            update_readings(active() ? thermal_runtime::current_telemetry() : thermal_model::Telemetry{});
    }

    void finish_name(bool commit) {
        if (!IsWindowVisible(name))
            return;
        try {
            if (commit) {
                auto n = utf8(name);
                if (!thermal_model::valid_name(n))
                    throw std::runtime_error("Name");
                profile().name = std::move(n);
            }
        } catch (...) {
            status_text(L"Nombre no válido.");
        }
        ShowWindow(name, SW_HIDE);
        ShowWindow(slot, SW_SHOW);
        sync();
        SetFocus(slot);
    }

    static LRESULT CALLBACK rename_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
        auto self = reinterpret_cast<Panel *>(data);
        if (m == WM_NCDESTROY) {
            RemoveWindowSubclass(h, rename_proc, id);
        } else if (m == WM_KEYDOWN && (w == VK_RETURN || w == VK_ESCAPE)) {
            self->finish_name(w == VK_RETURN);
            return 0;
        }
        return DefSubclassProc(h, m, w, l);
    }

    static LRESULT CALLBACK slot_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
        auto self = reinterpret_cast<Panel *>(data);
        if (m == WM_NCDESTROY)
            RemoveWindowSubclass(h, slot_proc, id);
        else if ((m == WM_CONTEXTMENU || m == WM_RBUTTONUP) && !active()) {
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            if (m == WM_RBUTTONUP)
                ClientToScreen(h, &pt);
            if (pt.x == -1 && pt.y == -1) {
                RECT r{};
                GetWindowRect(h, &r);
                pt = {r.left, r.bottom};
            }
            const gdi_engine::PopupItem menu[] = {{1, L"Renombrar perfil"}};
            {
                auto cmd = gdi_engine::popup_context_menu(h, pt, menu, 1);
                if (cmd == 1) {
                    try {
                        self->collect();
                        SetWindowTextW(self->name, wide(self->profile().name).c_str());
                        ShowWindow(self->slot, SW_HIDE);
                        ShowWindow(self->name, SW_SHOW);
                        SetFocus(self->name);
                        SendMessageW(self->name, EM_SETSEL, 0, -1);
                    } catch (...) {
                        self->status_text(L"No se pudo renombrar.");
                    }
                }
            }
            return 0;
        }
        return DefSubclassProc(h, m, w, l);
    }

    void command(int id, int code) {
        if (updating)
            return;
        if (id == graph_id && code == gdi_engine::GDI_ENGINE_CURVE_CHANGED) {
            if (active() || starting) {
                sync_graph();
                return;
            }
            try {
                gdi_engine::ThermalCurve a, b;
                if (!gdi_engine::get_curve_editor(graph, a, b))
                    return;
                auto cpu = model_curve(a), gpu = model_curve(b);
                if (!thermal_model::valid_curve(cpu) || !thermal_model::valid_curve(gpu))
                    throw std::runtime_error("Curve");
                profile().cpu = std::move(cpu);
                profile().gpu = std::move(gpu);
                update_markers();
            } catch (...) {
                sync_graph();
                status_text(L"No se pudo editar la curva.");
            }
            return;
        }
        if ((id == view_curve_id || id == view_history_id) && code == BN_CLICKED) {
            history_view = id == view_history_id;
            update_view();
            return;
        }
        if (id == gear_id && code == BN_CLICKED) {
            if (IsWindowVisible(name))
                finish_name(true);
            expanded = !expanded;
            layout_options();
            return;
        }
        if ((id == channel_id || id == gpu_channel_id) && code == BN_CLICKED) {
            gpu_selected = id == gpu_channel_id;
            InvalidateRect(channel_cpu, nullptr, FALSE);
            InvalidateRect(channel_gpu, nullptr, FALSE);
            sync_graph();
            return;
        }
        if (id == toggle_id && code == BN_CLICKED) {
            if (active()) {
                if (!thermal_runtime::stop())
                    status_text(L"No se pudo solicitar AUTO.");
                return;
            }
            if (starting)
                return;
            try {
                collect();
                if (IsWindowVisible(name))
                    finish_name(true);
                preferences_store::save_thermal(draft);
                starting = thermal_runtime::launch();
                refresh_state();
                status_text(starting ? L"Iniciando control térmico…" : L"No se pudo iniciar el controlador.");
            } catch (...) {
                starting = false;
                refresh_state();
                status_text(L"No se pudo iniciar.");
            }
            return;
        }
        if ((id == cpu_auto_id || id == gpu_auto_id) && code == BN_CLICKED && !starting) {
            auto before = profile().channels;
            auto bit = id == cpu_auto_id ? 1u : 2u;
            profile().channels ^= bit;
            try {
                if (active()) {
                    preferences_store::save_thermal(draft);
                    if (!thermal_runtime::set_channels(profile().channels)) {
                        profile().channels = before;
                        preferences_store::save_thermal(draft);
                        throw std::runtime_error("Thermal IPC");
                    }
                }
            } catch (...) {
                profile().channels = before;
                status_text(L"No se pudo cambiar AUTO.");
            }
            InvalidateRect(cpu_auto, nullptr, FALSE);
            InvalidateRect(gpu_auto, nullptr, FALSE);
            sync_graph();
            return;
        }
        if (active() || starting)
            return;
        if (id == slot_id && code == CBN_SELCHANGE) {
            auto next = SendMessageW(slot, CB_GETCURSEL, 0, 0);
            try {
                collect();
                if (next >= 0 && next < 4) {
                    draft.selected = static_cast<unsigned>(next);
                    sync();
                }
            } catch (...) {
                SendMessageW(slot, CB_SETCURSEL, draft.selected, 0);
            }
        } else if (id == save_id && code == BN_CLICKED) {
            try {
                collect();
                if (IsWindowVisible(name))
                    finish_name(true);
                preferences_store::save_thermal(draft);
                sync();
                status_text(L"Perfil guardado.");
            } catch (...) {
                status_text(L"No se pudo guardar.");
            }
        }
    }

    // Adapt hardware-domain curves to the engine's bounded UI model. Persistence,
    // interpolation for actual fan commands and IPC remain in PredatorNative.
    static gdi_engine::ThermalCurve graphic_curve(const thermal_model::Curve &input) {
        gdi_engine::ThermalCurve c;
        if (!thermal_model::valid_curve(input))
            return c;
        c.count = input.size();
        for (size_t i = 0; i < c.count; ++i)
            c.points[i] = {input[i].t, input[i].v};
        return c;
    }

    static thermal_model::Curve model_curve(const gdi_engine::ThermalCurve &input) {
        if (!input.valid())
            throw std::runtime_error("Invalid editor curve");
        thermal_model::Curve out;
        out.reserve(input.count);
        for (size_t i = 0; i < input.count; ++i)
            out.push_back({input.points[i].t, input.points[i].v});
        return out;
    }

    static void paint_history(HDC dc, RECT bounds, unsigned dpi, HFONT font, const gdi_engine::Theme &theme,
                              void *context) noexcept {
        auto &self = *static_cast<Panel *>(context);
        if (self.history)
            gdi_engine::temperature_chart(dc, bounds, dpi, font, theme, *self.history, GetTickCount64());
    }

    void update_markers() {
        if (!graph)
            return;
        const auto c = gdi_engine::thermal_curve_palette;
        std::array<gdi_engine::CurveMarker, 3> markers{
            {{L"CPU", readings.cpu, readings.cpu_percent, 127, c.cpu, 0},
             {L"GPU", readings.gpu, readings.gpu_percent, 127, c.gpu, 1},
             {L"Sistema", readings.system, 127, 127, c.system, -1}}};
        gdi_engine::set_curve_editor_markers(graph, markers);
    }

    void sync_graph() {
        if (!graph)
            return;
        const auto &p = profile();
        gdi_engine::set_curve_editor(graph, graphic_curve(p.cpu), graphic_curve(p.gpu), gpu_selected,
                                     p.channels);
        update_markers();
    }

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        auto self = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (m == WM_NCCREATE) {
            self = static_cast<Panel *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        if (self) {
            switch (m) {
            case WM_ERASEBKGND:
                return dark_ui::erase(h, w);
            case WM_SIZE:
                if (self->graph)
                    self->layout_options();
                return 0;
            case WM_TIMER:
                if (w == monitor_timer) {
                    self->tick();
                    return 0;
                }
                break;
            case WM_DESTROY:
                KillTimer(h, monitor_timer);
                RemovePropW(GetParent(h), thermal_runtime::view_name);
                break;
            case WM_COMMAND:
                self->command(LOWORD(w), HIWORD(w));
                return 0;
            case WM_DRAWITEM: {
                auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
                if (d.CtlID == gear_id || d.CtlID == channel_id || d.CtlID == gpu_channel_id ||
                    d.CtlID == view_curve_id || d.CtlID == view_history_id) {
                    const bool on = d.CtlID == gear_id         ? self->expanded
                                    : d.CtlID == view_curve_id ? !self->history_view
                                    : d.CtlID == view_history_id
                                        ? self->history_view
                                        : (d.CtlID == gpu_channel_id) == self->gpu_selected;
                    using namespace gdi_engine;
                    const auto colors = thermal_curve_palette;
                    if (d.CtlID == gear_id)
                        paint_host_choice(d, on, nullptr, predator_action_icon<PredatorGlyph::ActionGear>,
                                          dark_ui::fg);
                    else if (d.CtlID == view_curve_id || d.CtlID == view_history_id)
                        paint_host_choice(d, on, nullptr,
                                          d.CtlID == view_curve_id ? host_glyph_icon<Glyph::CurveEditor>
                                                                   : host_glyph_icon<Glyph::HistoryChart>,
                                          on ? dark_ui::blue : dark_ui::fg);
                    else
                        paint_host_choice(d, on, d.CtlID == channel_id ? L"CPU" : L"GPU", nullptr,
                                          d.CtlID == channel_id ? colors.cpu : colors.gpu);
                    return TRUE;
                }
                if (d.CtlID == cpu_auto_id || d.CtlID == gpu_auto_id) {
                    gdi_engine::paint_host_toggle(
                        d, !(self->profile().channels & (d.CtlID == cpu_auto_id ? 1u : 2u)));
                    return TRUE;
                }
                break;
            }
            case WM_CTLCOLORSTATIC:
            case WM_CTLCOLOREDIT:
            case WM_CTLCOLORLISTBOX:
            case WM_CTLCOLORBTN:
                return dark_ui::colors(m, w, l);
            }
        }
        return DefWindowProcW(h, m, w, l);
    }

    void create(HWND parent, HFONT f, HFONT title, HFONT hint, int d, int top) {
        font = f;
        heading = title;
        help = hint;
        dpi = d;
        draft = preferences_store::load().thermal;
        auto inst = GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.hInstance = inst;
        wc.hbrBackground = nullptr;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpfnWndProc = proc;
        wc.lpszClassName = L"PredatorNative.ThermalPanel";
        if (!RegisterClassW(&wc))
            throw std::runtime_error("Thermal panel class");
        panel = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN, 0,
                                px(top), px(predator::settings::layout::width), px(height()), parent, nullptr,
                                inst, this);
        if (!panel)
            throw std::runtime_error("Thermal panel");
#ifdef PREDATOR_NEXUS_SHARED
        nexus::ui::build_thermal(*this);
#else
        profile_label = add(L"STATIC", L"", SS_ENDELLIPSIS, 16, 0, 98, 28);
        SendMessageW(profile_label, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
        add(L"STATIC", L"CPU AUTO", 0, 118, 0, 70, 28);
        cpu_auto = add(L"BUTTON", L"CPU AUTO", BS_OWNERDRAW | WS_TABSTOP, 190, 4, 40, 20, cpu_auto_id);
        add(L"STATIC", L"GPU AUTO", 0, 234, 0, 70, 28);
        gpu_auto = add(L"BUTTON", L"GPU AUTO", BS_OWNERDRAW | WS_TABSTOP, 306, 4, 40, 20, gpu_auto_id);
        edit_label = add(L"STATIC", L"Editar", 0, 376, 0, 30, 28);
        channel_cpu = add(L"BUTTON", L"CPU", BS_OWNERDRAW | WS_TABSTOP, 418, 0, 32, 28, channel_id);
        channel_gpu = add(L"BUTTON", L"GPU", BS_OWNERDRAW | WS_TABSTOP, 456, 0, 32, 28, gpu_channel_id);
        view_curve = add(L"BUTTON", L"Curvas", BS_OWNERDRAW | WS_TABSTOP, 494, 0, 32, 28, view_curve_id);
        view_history =
            add(L"BUTTON", L"Historial", BS_OWNERDRAW | WS_TABSTOP, 532, 0, 32, 28, view_history_id);
        gear = add(L"BUTTON", L"Ajustes térmicos", BS_OWNERDRAW | WS_TABSTOP, 570, 0, 32, 28, gear_id);
        auto opt = [&](const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h,
                       int id = 0) {
            auto c = add(cls, text, style, x, y, w, h, id);
            options.push_back(c);
            return c;
        };
        const int profile_w = text_width(L"Perfil térmico"), profile_x = 16 + profile_w + 6;
        opt(L"STATIC", L"Perfil térmico", 0, 16, 34, profile_w, 30);
        slot = opt(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, profile_x, 34, 367 - profile_x - 6, 180,
                   slot_id);
        name =
            add(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, profile_x, 34, 367 - profile_x - 6, 30, name_id);
        SendMessageW(name, EM_SETLIMITTEXT, 32, 0);
        ShowWindow(name, SW_HIDE);
        SetWindowSubclass(slot, slot_proc, 1, reinterpret_cast<DWORD_PTR>(this));
        SetWindowSubclass(name, rename_proc, 1, reinterpret_cast<DWORD_PTR>(this));
        save = opt(L"BUTTON", L"Guardar", WS_TABSTOP, 367, 34, 114, 30, save_id);
        gdi_engine::set_action_presentation(save, dark_ui::action_presentation<dark_ui::PG::ActionSave>());
        toggle = opt(L"BUTTON", L"Iniciar", WS_TABSTOP, 487, 34, 115, 30, toggle_id);
        gdi_engine::ActionPresentation presentation;
        presentation.custom_glyph = gdi_engine::Glyph::Play;
        gdi_engine::set_action_presentation(toggle, presentation);
        auto param = [&](const wchar_t *t, int x, int w, int id, int list_height) {
            int label_width = text_width(t);
            opt(L"STATIC", t, 0, x, 70, label_width, 30);
            return opt(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, x + label_width + 6, 70,
                       w - label_width - 6, list_height, id);
        };
        minutes = param(L"Intervalo", 16, 191, interval_id, 240);
        for (auto v : thermal_model::intervals)
            append(minutes, v < 60 ? std::to_wstring(v) + (v == 1 ? L" segundo" : L" segundos")
                                   : std::to_wstring(v / 60) + (v == 60 ? L" minuto" : L" minutos"));
        hysteresis = param(L"Histéresis", 213, 191, hyst_id, 160);
        for (unsigned v = 1; v <= 5; ++v)
            append(hysteresis, std::to_wstring(v) + L" °C");
        quant = param(L"Cuantización", 410, 192, quant_id, 150);
        for (auto v : thermal_model::quantizers)
            append(quant, std::to_wstring(v) + L" %");
#endif
#ifdef PREDATOR_NEXUS_SHARED
        graph=nexus::ui::thermal_editor(panel,graph_id,font,graphic_curve(profile().cpu),graphic_curve(profile().gpu));
        if(!graph) throw std::runtime_error("Thermal graph");
#else
        graph = gdi_engine::create_curve_editor(panel, graph_id, graphic_curve(profile().cpu),
                                                graphic_curve(profile().gpu));
        if (!graph)
            throw std::runtime_error("Thermal graph");
        SendMessageW(graph, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
#endif
        sync();
        layout_options();
        update_view();
        refresh_state();
    }
};
}
