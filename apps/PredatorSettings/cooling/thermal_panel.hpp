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
#include "preferences/preferences_store.hpp"
#include "ui/dark_ui.hpp"
#include <GDICurve.hpp>
#include <GDIPopup.hpp>
#include "history_graph.hpp"
#include "system/settings_model.hpp"
#include "../../common/ipc_names.hpp"

namespace thermal_panel {
// Presence means exclusive control. No handle or polling is retained by the GUI.
bool active() noexcept;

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

    void update_hint(bool running);

    void update_view();

    void layout_options();

    void resize_viewport(int h, int width = 0);

    int height() const {
        return base_height + predator::settings::layout::thermal_status_height;
    }

    std::wstring last_status;

    void status_text(const wchar_t *value);

    static constexpr int slot_id = 740, name_id = 741, interval_id = 742, channel_id = 743, save_id = 744,
                         toggle_id = 745, quant_id = 746, hyst_id = 747, cpu_auto_id = 748, gpu_auto_id = 750,
                         gear_id = 751, gpu_channel_id = 752, view_curve_id = 753, view_history_id = 754,
                         graph_id = 755;

    HWND add(const wchar_t *cls, const wchar_t *label, DWORD style, int x, int y, int w, int h, int id = 0);

    int text_width(const wchar_t *t) const;

    static std::wstring wide(const std::string &s);

    static std::string utf8(HWND h);

    thermal_model::Profile &profile() {
        return draft.slots[draft.selected];
    }

    static void append(HWND h, const std::wstring &s) {
        SendMessageW(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s.c_str()));
    }

    void collect();

    void sync();

    void reload();

    bool visible() const {
        return panel && IsWindowVisible(panel) && !IsIconic(GetParent(panel));
    }

    void update_readings(thermal_model::Telemetry t);

    void record(thermal_model::Telemetry t, uint64_t stamp);

    void tick();

    void show(bool on);

    void refresh_state();

    void state_changed(WPARAM code);

    void finish_name(bool commit);

    static LRESULT CALLBACK rename_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data);

    static LRESULT CALLBACK slot_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data);

    void command(int id, int code);

    // Adapt hardware-domain curves to the engine's bounded UI model. Persistence,
    // interpolation for actual fan commands and IPC remain in PredatorNative.
    static gdi_engine::ThermalCurve graphic_curve(const thermal_model::Curve &input);

    static thermal_model::Curve model_curve(const gdi_engine::ThermalCurve &input);

    static void paint_history(HDC dc, RECT bounds, unsigned dpi, HFONT font, const gdi_engine::Theme &theme,
                              void *context) noexcept;

    void update_markers();

    void sync_graph();

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);

    void create(HWND parent, HFONT f, HFONT title, HFONT hint, int d, int top);
};
}
