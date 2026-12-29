#pragma once
#include "system/settings/settings_model.hpp"
#include "hotkeys/host/hotkeys_host.hpp"
#include "system/settings/settings_panel.hpp"
#include "ui/dark_ui.hpp"
#include <GDIPredatorActiveCard.hpp>
#include "ui/ui_status.hpp"
#include "predator/power/profiles.hpp"
#include "predator/wmi/wmi.hpp"
#include <thread>
#include <vector>
#include <array>
#include <optional>
#include <stdexcept>

namespace hotkeys_panel {
inline constexpr int gap = predator::settings::layout::vertical_gap;
// Every label is 18 high and every row is separated by the same gap.
inline constexpr int card_y = 19 + gap, select_y = card_y + hotkeys_model::layout::card_height + gap,
                     tiles_y = select_y + 18 + gap, checks_y = tiles_y + 60 + gap,
                     source_label_y = checks_y + 26 + gap, source_y = source_label_y + 18 + gap,
                     eco_y = source_y + 30 + gap, turbo_y = eco_y + 30 + gap;
inline constexpr int profile_card = 820, tile = 821, cycle = 826;
inline constexpr int eco_threshold_id = 841, turbo_oc_id = 842, ac_profile_id = 843, battery_profile_id = 844;
inline constexpr GUID source_guid = {
    0x5d3e9a59, 0xe9d5, 0x4b00, {0xa6, 0xbd, 0xff, 0x34, 0xff, 0x51, 0x65, 0x48}};
inline constexpr GUID percent_guid = {
    0xa7ad8041, 0xb45a, 0x4cae, {0x87, 0xa3, 0xee, 0xcb, 0xb4, 0x68, 0xa9, 0xe1}};

class Panel {
    HWND parent{}, current{}, eco_threshold{}, turbo_switch{}, eco_label{}, ac_combo{}, battery_combo{};
    std::array<HWND, 5> tiles{}, cycles{};
    std::vector<HWND> controls;
    HFONT font{}, heading{}, value_font{}, battery_font{};
    int dpi = 96, top = 0;
    bool shown = false, loaded = false, window_visible = true;
    hotkeys_model::Preferences prefs{};
    std::optional<predator::ProfileStatus> observed;
    HPOWERNOTIFY source_notify{}, percent_notify{};
    std::thread worker;
    bool pending = false;

    struct Result {
        std::optional<predator::ProfileStatus> profile;
        bool failed = false;
        std::optional<predator::Profile> changed;
    };

    Result result;

    int px(int n) const;

    HWND control(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int ht,
                 int id = 0, bool bold = false);

    void enable(HWND h, bool v);

    void error(const wchar_t *s);

    void sync();

    void eco_text(unsigned threshold);

    void start_work(std::optional<predator::Profile> target = {});

    void persist(hotkeys_model::Preferences p);

    void notifications(bool on);

public:
    ~Panel();

    void create(HWND h, HFONT f, HFONT title, HFONT values, HFONT battery, int d, int y);

    int height() const;

    bool scroll(HWND slider, int code);

    void show(bool on);

    void visible(bool on);

    void paint(HDC dc);

    bool draw(const DRAWITEMSTRUCT &d);

    bool command(int id, int code);

    void refresh();

    void state_changed();

    HANDLE worker_handle() noexcept;

    void done();

    void join_for_shutdown();

    void close();
};
}
