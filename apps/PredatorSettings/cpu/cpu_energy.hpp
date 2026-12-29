#pragma once
#include "cpu_power.hpp"
#include "cpu_presets.hpp"
#include "preferences/preferences_store.hpp"
#include "ui/dark_ui.hpp"
#include "system/settings/settings_model.hpp"
#include "ui/ui_status.hpp"

namespace cpu_energy {
using cpu_presets::Values;
inline constexpr GUID parking_min = {
    0x0cc5b647, 0xc1df, 0x4637, {0x89, 0x1a, 0xde, 0xc3, 0x5c, 0x31, 0x85, 0x83}};
inline constexpr GUID parking_max = {
    0xea062031, 0x0e34, 0x4ff1, {0x9b, 0x6d, 0xeb, 0x10, 0x59, 0x33, 0x40, 0x28}};
inline constexpr GUID short_sched = {
    0xbae08b81, 0x2d5e, 0x4688, {0xad, 0x6a, 0x13, 0x24, 0x33, 0x56, 0x65, 0x4b}};
inline constexpr GUID long_sched = {
    0x93b8b6dc, 0x0698, 0x4d1c, {0x9e, 0xe4, 0x06, 0x44, 0xe9, 0x00, 0xc8, 0x5d}};

GUID id(unsigned i);

bool ac(unsigned i);

GUID active();

GUID personality(const GUID &scheme);

Values read(const GUID &scheme, bool defaults);

void apply(const Values &desired);

class Panel {
    HWND combo{}, reset{}, copy_button{}, apply_button{}, error_label{};
    std::array<HWND, 2> source_labels{};
    std::array<HWND, 26> fields{};
    std::array<HWND, 20> spins{};
    std::array<RECT, 26> field_bounds{};
    HFONT font{};
    int dpi = 96;
    cpu_presets::Settings config{};
    Values defaults = cpu_presets::reference;
    Values current = cpu_presets::reference;
    // Unapplied custom edits. They survive tab changes and minimizing.
    std::array<std::optional<Values>, 2> drafts{};
    std::optional<cpu_presets::Issue> issue{};
    bool current_valid = false, populating = false;
    int power_source = -1;
    bool ready = false, defaults_valid = false;
    unsigned selected = 0;
    static constexpr UINT_PTR live_timer = 760;

    int px(int n) const;

    HWND add(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int code = 0);

    void refresh_live();

    Values displayed() const;

    bool custom() const noexcept;

    bool editable(unsigned i) const noexcept;

    bool unapplied(unsigned slot) const noexcept;

    void capture();

    std::wstring field_error();

    void validate();

    void refresh_names();

    void refresh_source();

    void copy_from();

    void load();

    void paint_marks(HDC dc);

    // The values remain in the original HWNDs for reads and writes. In locked mode
    // the panel presents a read-only value cell using the engine's shared paint primitives.
    void paint_locked(HDC dc);

    void populate();

    Values collect();

    void command(int code, int notification);

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);

public:
    HWND panel{};
    static constexpr int gap = predator::settings::layout::vertical_gap,
                         first_row = 30 + gap + 18 + gap + 18 + gap, row_step = 23 + gap,
                         error_y = first_row + 8 * row_step,
                         buttons_y = error_y + 18 + gap;
    static constexpr int height = buttons_y + 26 + gap;

    void create(HWND parent, HFONT f, int d, int top);

    void show(bool visible);
};
}
