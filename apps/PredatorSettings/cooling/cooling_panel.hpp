#pragma once
#include <windows.h>
#include <commctrl.h>
#include <array>
#include <string>
#include <optional>
#include <stdexcept>
#include "ui/dark_ui.hpp"
#include "history_graph.hpp"
#include "ui/ui_status.hpp"
#include "cooling_model.hpp"
#include "system/settings/settings_model.hpp"
#include "preferences/preferences_store.hpp"
#include "predator/power/fans.hpp"
#include "predator/power/sensors.hpp"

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

    int px(int n) const;

    HWND add(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int id = 0);

    void draw_switch(const DRAWITEMSTRUCT &d);

    static constexpr int gap = predator::settings::layout::vertical_gap;
    static constexpr int rpm_top = 30 + gap, manual_top = rpm_top + 24;

    int graph_top() const;

    void paint(HWND h);

    void update_history_hint();

    void redraw_history();

    void record(predator::SensorChannel channel, std::optional<uint16_t> v, uint64_t tick);

    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l);

    void create(HWND p, HFONT f, HFONT values, HFONT help, int d, int top);

    bool manual() const;

    bool manual_values() const;

    bool channel_manual(int i) const;

    static constexpr int mode_height = predator::settings::layout::thermal_mode_height;

    int height() const;

    void resize_viewport(int h, int width = 0);

    void set_thermal(bool on);

    gdi_engine::ActionPresentation mode_presentation(int i) const;

    int selected_mode() const noexcept;

    void select_mode();

    void show(bool b);

    void enable(bool b);

    void sync();

    void observe(std::optional<predator::FansState> s, bool force = false);

    void accepted(predator::cooling::Request r);

    void set_rpm(int i, std::optional<uint16_t> rpm);

    void clear_rpms();

    std::optional<predator::cooling::Request> request_mode();

    predator::cooling::Request request_for(predator::cooling::Mode m, unsigned expected) const;

    std::optional<predator::cooling::Request> request_auto(int i);

    int index(HWND h) const;

    std::optional<predator::cooling::Request> request_speed(HWND h, bool edit, bool commit);
};
}
