#pragma once
#ifdef PREDATOR_NEXUS_SHARED
#include "preferences_store.hpp"
#include <nexus/services/cpu/energy.hpp>
#include <nexus/ui/energy_panel.hpp>
namespace cpu_energy {
class Panel : public nexus::ui::energy::Panel {
public:
    Panel() {
        source.presets=cpu_presets::presets;
        std::copy_n(cpu_presets::names,9,source.names.begin());
        source.load=[] {
            auto c=preferences_store::load().cpu;
            return Settings{c.selected,c.custom};
        };
        source.read=[](bool use_defaults){return nexus::energy::read(nexus::energy::active(),use_defaults);};
        source.live=nexus::energy::live;
        source.apply=[](const auto &v,const Settings &s){
            nexus::energy::apply(v);
            preferences_store::save_cpu(cpu_presets::Settings{s.selected,s.custom});
        };
    }
};
}
#else
#pragma once
#include "cpu_power.hpp"
#include "cpu_presets.hpp"
#include "preferences_store.hpp"
#include "dark_ui.hpp"
#include "settings_model.hpp"
#include "ui_status.hpp"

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

inline GUID id(unsigned i) {
    if (i >= 20)
        return i < 22 ? cpu_power::ids[3] : i < 24 ? short_sched : long_sched;
    const auto row = i / 4;
    auto g = row < 3 ? cpu_power::ids[row] : row == 3 ? parking_min : parking_max;
    if (i % 2)
        ++g.Data4[7];
    return g;
}

inline bool ac(unsigned i) {
    return i < 20 ? i % 4 < 2 : i % 2 == 0;
}

inline GUID active() {
    GUID *p = nullptr;
    if (PowerGetActiveScheme(nullptr, &p) != ERROR_SUCCESS || !p)
        throw std::runtime_error("Active power plan");
    auto g = *p;
    LocalFree(p);
    return g;
}

inline GUID personality(const GUID &scheme) {
    constexpr GUID balanced = {0x381b4222, 0xf694, 0x41f0, {0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e}},
                   high = {0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c}},
                   saver = {0xa1841308, 0x3541, 0x4fab, {0xbc, 0x81, 0xf7, 0x15, 0x56, 0xf2, 0x0b, 0x4a}};
    if (cpu_power::same(scheme, balanced) || cpu_power::same(scheme, high) || cpu_power::same(scheme, saver))
        return scheme;
    GUID g{};
    DWORD bytes = sizeof(g), type = 0;
    if (PowerReadACValue(nullptr, &scheme, &NO_SUBGROUP_GUID, &GUID_POWERSCHEME_PERSONALITY, &type,
                         reinterpret_cast<UCHAR *>(&g), &bytes) != ERROR_SUCCESS ||
        bytes != sizeof(g))
        throw std::runtime_error("Power scheme personality");
    return g;
}

inline Values read(const GUID &scheme, bool defaults) {
    const auto default_scheme = defaults ? personality(scheme) : scheme;
    Values v = cpu_presets::reference;
    for (unsigned i = 0; i < v.size(); ++i) {
        if (cpu_presets::dynamic(i))
            continue;
        auto g = id(i);
        DWORD n = 0;
        DWORD rc =
            defaults
                ? (ac(i) ? PowerReadACDefaultIndex(nullptr, &default_scheme, &cpu_power::subgroup, &g, &n)
                         : PowerReadDCDefaultIndex(nullptr, &default_scheme, &cpu_power::subgroup, &g, &n))
                : (ac(i) ? PowerReadACValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n)
                         : PowerReadDCValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n));
        if (rc != ERROR_SUCCESS)
            throw std::runtime_error("CPU power parameter unavailable");
        v[i] = n;
    }
    if (!cpu_presets::valid(v))
        throw std::runtime_error("CPU power values invalid");
    return v;
}

inline void apply(const Values &desired) {
    if (!cpu_presets::valid(desired))
        throw std::invalid_argument("CPU power bounds");
    auto scheme = active();
    auto before = read(scheme, false);
    auto order = cpu_power_model::order(before, desired);
    std::array<unsigned, 26> changed{};
    unsigned count = 0;
    auto put = [&](unsigned i, unsigned n) {
        auto g = id(i);
        return (ac(i)
                    ? PowerWriteACValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, n)
                    : PowerWriteDCValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, n)) == ERROR_SUCCESS;
    };
    try {
        for (auto i : order)
            if (!cpu_presets::dynamic(i) && desired[i] != before[i]) {
                if (!put(i, desired[i]))
                    throw std::runtime_error("CPU power write");
                changed[count++] = i;
            }
        if (!cpu_power::same(active(), scheme))
            throw std::runtime_error("Power plan changed");
        if (count != 0 && PowerSetActiveScheme(nullptr, &scheme) != ERROR_SUCCESS)
            throw std::runtime_error("Power plan activation");
        if (!cpu_presets::matches(read(scheme, false), desired))
            throw std::runtime_error("CPU power confirmation");
    } catch (...) {
        while (count) {
            auto i = changed[--count];
            put(i, before[i]);
        }
        try {
            if (cpu_power::same(active(), scheme))
                PowerSetActiveScheme(nullptr, &scheme);
        } catch (...) {}
        throw;
    }
}

class Panel {
    HWND combo{}, reset{}, apply_button{};
    std::array<HWND, 26> fields{};
    std::array<HWND, 20> spins{};
    std::array<RECT, 26> field_bounds{};
    HFONT font{};
    int dpi = 96;
    cpu_presets::Settings config{};
    Values defaults = cpu_presets::reference;
    bool ready = false, defaults_valid = false;
    unsigned selected = 0;
    static constexpr UINT_PTR live_timer = 760;

    int px(int n) const {
        return MulDiv(n, dpi, 96);
    }

    HWND add(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int code = 0) {
        if (lstrcmpiW(cls, L"STATIC") == 0)
            style |= SS_CENTERIMAGE;
        auto c = dark_ui::create_control(
            0, cls, txt, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(w), px(h), panel,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(code)), GetModuleHandleW(nullptr), nullptr);
        if (!c)
            throw std::runtime_error("CPU control");
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        gdi_engine::attach_native_control(c, cls, style);
        if (gdi_engine::is_rounded_dropdown(c))
            gdi_engine::place(c, px(x), px(y), px(w), px(code == 1 ? 30 : 23));
        return c;
    }

    void refresh_live() {
        if (!panel || !IsWindowVisible(panel))
            return;
        try {
            auto scheme = active();
            for (unsigned i = 0; i < 20; ++i)
                if (cpu_presets::dynamic(i)) {
                    auto g = id(i);
                    DWORD n = 0;
                    auto rc = ac(i) ? PowerReadACValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n)
                                    : PowerReadDCValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n);
                    auto text = rc == ERROR_SUCCESS && n <= 100 ? std::to_wstring(n) : L"—";
                    wchar_t old[16]{};
                    GetWindowTextW(fields[i], old, 16);
                    if (text != old) {
                        SetWindowTextW(fields[i], text.c_str());
                        InvalidateRect(panel, &field_bounds[i], FALSE);
                    }
                }
        } catch (...) {
            for (unsigned i = 0; i < 20; ++i)
                if (cpu_presets::dynamic(i)) {
                    SetWindowTextW(fields[i], L"—");
                    InvalidateRect(panel, &field_bounds[i], FALSE);
                }
        }
    }

    Values displayed() const {
        return selected == 0  ? defaults
               : selected < 7 ? cpu_presets::presets[selected]
                              : config.custom[selected - 7];
    }

    bool editable(unsigned i) const noexcept {
        return ready && selected >= 7 && !cpu_presets::dynamic(i);
    }

    // The values remain in the original HWNDs for reads and writes. In locked mode
    // the panel presents a read-only value cell using the engine's shared paint primitives.
    void paint_locked(HDC dc) {
        auto t = gdi_engine::theme_for_window(panel);
        auto dark = gdi_engine::inherited_dark(panel).value_or(false);
        gdi_engine::DrawContext c(dc, dpi, t);
        for (unsigned i = 0; i < 26; ++i) {
            if (!fields[i] || editable(i))
                continue;
            auto r = field_bounds[i];
            if (!RectVisible(dc, &r))
                continue;
            const auto kind = cpu_presets::dynamic(i) ? gdi_engine::ReadonlyValueKind::Dynamic
                                                      : gdi_engine::ReadonlyValueKind::Preset;
            wchar_t value[128]{};
            if (i < 20)
                GetWindowTextW(fields[i], value, 128);
            else {
                auto index = SendMessageW(fields[i], CB_GETCURSEL, 0, 0);
                if (index >= 0 && SendMessageW(fields[i], CB_GETLBTEXTLEN, index, 0) < 128)
                    SendMessageW(fields[i], CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(value));
            }
            gdi_engine::paint_readonly_value(dc, r, dpi, t, font, value, kind, dark);
        }
        const auto live_ink =
            gdi_engine::readonly_value_colors(t, dark, gdi_engine::ReadonlyValueKind::Dynamic).ink;
        const auto preset_ink =
            gdi_engine::readonly_value_colors(t, dark, gdi_engine::ReadonlyValueKind::Preset).ink;
        c.text({px(190), px(buttons_y), px(310), px(buttons_y + 26)}, L"Dinámico", font, live_ink,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        c.text({px(310), px(buttons_y), px(428), px(buttons_y + 26)}, L"Predefinido", font, preset_ink,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    void populate() {
        auto v = displayed();
        bool edit = ready && selected >= 7;
        for (unsigned i = 0; i < 26; ++i) {
            const bool enabled = editable(i);
            if (!cpu_presets::dynamic(i)) {
                if (i < 20)
                    SetWindowTextW(fields[i],
                                   selected == 0 && !defaults_valid ? L"" : std::to_wstring(v[i]).c_str());
                else
                    SendMessageW(fields[i], CB_SETCURSEL,
                                 selected == 0 && !defaults_valid ? static_cast<WPARAM>(-1) : v[i], 0);
            }
            gdi_engine::set_native_enabled(fields[i], enabled);
            gdi_engine::set_native_visible(fields[i], enabled);
            if (i < 20) {
                gdi_engine::set_native_enabled(spins[i], enabled);
                gdi_engine::set_native_visible(spins[i], enabled);
            }
            InvalidateRect(panel, &field_bounds[i], TRUE);
        }
        gdi_engine::set_native_enabled(reset, edit && defaults_valid);
        gdi_engine::set_native_enabled(apply_button, ready && (selected != 0 || defaults_valid));
    }

    Values collect() {
        auto v = displayed();
        if (selected < 7)
            return v;
        for (unsigned i = 0; i < 26; ++i) {
            if (cpu_presets::dynamic(i))
                continue;
            if (i < 20) {
                wchar_t b[16]{};
                GetWindowTextW(fields[i], b, 16);
                auto p = cpu_power_model::percent_text(b);
                if (!p)
                    throw std::runtime_error("CPU percentage");
                v[i] = *p;
            } else {
                auto n = SendMessageW(fields[i], CB_GETCURSEL, 0, 0);
                if (n < 0)
                    throw std::runtime_error("CPU selection");
                v[i] = static_cast<unsigned>(n);
            }
        }
        if (!cpu_presets::valid(v))
            throw std::runtime_error("CPU limits");
        return v;
    }

    void command(int code, int notification) {
        if (code == 1 && notification == CBN_SELCHANGE) {
            if (selected >= 7) {
                try {
                    config.custom[selected - 7] = collect();
                } catch (...) {}
            }
            auto n = SendMessageW(combo, CB_GETCURSEL, 0, 0);
            if (n >= 0 && n < 9)
                selected = static_cast<unsigned>(n);
            populate();
        } else if (code == 2 && notification == BN_CLICKED && selected >= 7 && defaults_valid) {
            config.custom[selected - 7] = defaults;
            populate();
        } else if (code == 3 && notification == BN_CLICKED && ready) {
            auto v = collect();
            auto next = config;
            next.selected = selected;
            if (selected >= 7)
                next.custom[selected - 7] = v;
            apply(v);
            preferences_store::save_cpu(next);
            config = next;
            ui_status::show(panel, L"Perfil energético aplicado");
        }
    }

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        auto p = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (m == WM_NCCREATE) {
            p = static_cast<Panel *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
        }
        if (p)
            try {
                if (m == WM_ERASEBKGND)
                    return dark_ui::erase(h, w);
                if (m == WM_PAINT) {
                    gdi_engine::PaintScope ps(h);
                    gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) { p->paint_locked(dc); });
                    return 0;
                }
                if (m == gdi_engine::gdi_engine_theme_changed() || m == WM_THEMECHANGED ||
                    m == WM_SYSCOLORCHANGE) {
                    InvalidateRect(h, nullptr, TRUE);
                    return 0;
                }
                if (m == WM_TIMER && w == live_timer) {
                    p->refresh_live();
                    return 0;
                }
                if (m == WM_DESTROY)
                    KillTimer(h, live_timer);
                if (m == WM_COMMAND) {
                    p->command(LOWORD(w), HIWORD(w));
                    return 0;
                }
                if (m == WM_CTLCOLORSTATIC || m == WM_CTLCOLOREDIT || m == WM_CTLCOLORLISTBOX ||
                    m == WM_CTLCOLORBTN)
                    return dark_ui::colors(m, w, l);
            } catch (...) {
                ui_status::show(h, L"No se pudo aplicar la configuración energética. Revisa los valores.");
                return 0;
            }
        return DefWindowProcW(h, m, w, l);
    }

public:
    HWND panel{};
    static constexpr int gap = predator::settings::layout::vertical_gap,
                         first_row = 30 + gap + 18 + gap + 18 + gap, row_step = 23 + gap,
                         buttons_y = first_row + 8 * row_step;
    static constexpr int height = buttons_y + 26 + gap;

    void create(HWND parent, HFONT f, int d, int top) {
        font = f;
        dpi = d;
        WNDCLASSW wc{};
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpfnWndProc = proc;
        wc.hbrBackground = nullptr;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"PredatorNative.CpuEnergy";
        if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            throw std::runtime_error("CPU panel class");
        panel = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN, 0,
                                px(top), px(predator::settings::layout::width), px(height), parent, nullptr,
                                wc.hInstance, this);
        if (!panel)
            throw std::runtime_error("CPU panel");
        const wchar_t *names[] = {L"Estado Min [%]",  L"Estado Max [%]", L"EPP [%]",       L"Núcleos Min [%]",
                                  L"Núcleos Max [%]", L"Turbo Boost",    L"Tareas cortas", L"Tareas largas"};
        int label_width = 0;
        HDC dc = GetDC(panel);
        if (dc) {
            auto old = SelectObject(dc, font);
            auto measure = [&](const wchar_t *t) {
                SIZE z{};
                GetTextExtentPoint32W(dc, t, lstrlenW(t), &z);
                label_width = (std::max)(label_width, MulDiv(z.cx, 96, dpi) + 2);
            };
            measure(L"Perfil energético");
            for (auto t : names)
                measure(t);
            SelectObject(dc, old);
            ReleaseDC(panel, dc);
        } else
            label_width = 112;
        const int start = 16 + label_width + 6, cell = (602 - start - 18) / 4, step = cell + 6;
        add(L"STATIC", L"Perfil energético", SS_RIGHT, 16, 0, label_width, 30);
        combo = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, start, 0, 602 - start, 240, 1);
        for (auto n : cpu_presets::names)
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
        add(L"STATIC", L"CA", SS_CENTER, start, 36, cell * 2 + 6, 18);
        add(L"STATIC", L"Batería", SS_CENTER, start + step * 2, 36, cell * 2 + 6, 18);
        for (int j = 0; j < 4; ++j)
            add(L"STATIC", j % 2 ? L"P-Core" : L"E-Core", SS_CENTER, start + step * j, 60, cell, 18);
        const wchar_t *boost[] = {L"Deshabilitado",        L"Habilitado",         L"Agresivo",
                                  L"Eficiente habilitado", L"Eficiente agresivo", L"Agresivo garantizado",
                                  L"Eficiente garantizado"};
        const wchar_t *sched[] = {L"Todos",  L"Solo P",     L"Preferir P",
                                  L"Solo E", L"Preferir E", L"Automático"};
        for (int r = 0; r < 8; ++r) {
            int y = first_row + r * row_step;
            add(L"STATIC", names[r], SS_RIGHT, 16, y, label_width, 23);
            if (r < 5)
                for (int j = 0; j < 4; ++j) {
                    int i = r * 4 + j;
                    field_bounds[i] = {px(start + step * j), px(y), px(start + step * j + cell), px(y + 23)};
                    auto c = fields[i] = add(L"EDIT", L"", ES_NUMBER | ES_CENTER | WS_TABSTOP,
                                             start + step * j, y, cell - 20, 23);
                    SendMessageW(c, EM_SETLIMITTEXT, 3, 0);
                    spins[i] = gdi_engine::attach_numeric_stepper(c, 31000 + i, 0, 100);
                    if (!spins[i])
                        throw std::runtime_error("CPU stepper");
                    gdi_engine::place_numeric_stepper(
                        c, {px(start + step * j), px(y), px(start + step * j + cell), px(y + 23)});
                }
            else
                for (int j = 0; j < 2; ++j) {
                    int i = 20 + (r - 5) * 2 + j;
                    field_bounds[i] = {px(start + step * 2 * j), px(y),
                                       px(start + step * 2 * j + cell * 2 + 6), px(y + 23)};
                    auto c = fields[i] = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP,
                                             start + step * 2 * j, y, cell * 2 + 6, 180);
                    for (int k = 0; k < (r == 5 ? 7 : 6); ++k)
                        SendMessageW(c, CB_ADDSTRING, 0,
                                     reinterpret_cast<LPARAM>(r == 5 ? boost[k] : sched[k]));
                }
        }
        reset = add(L"BUTTON", L"Restablecer", WS_TABSTOP, 16, buttons_y, 170, 26, 2);
        apply_button = add(L"BUTTON", L"Aplicar cambios", WS_TABSTOP, 432, buttons_y, 170, 26, 3);
        gdi_engine::set_action_presentation(reset, dark_ui::action_presentation<dark_ui::PG::ActionReset>());
        gdi_engine::set_action_presentation(apply_button,
                                            dark_ui::action_presentation<dark_ui::PG::ActionCheck>());
    }

    void show(bool visible) {
        if (!panel)
            return;
        if (visible && !IsWindowVisible(panel)) {
            ready = false;
            defaults_valid = false;
            try {
                config = preferences_store::load().cpu;
                auto scheme = active();
                auto current = read(scheme, false);
                try {
                    defaults = read(scheme, true);
                    defaults_valid = true;
                } catch (...) {}
                selected = config.selected;
                bool matched = false;
                for (unsigned i = 0; i < 9; ++i) {
                    if (i == 0 && !defaults_valid)
                        continue;
                    auto v = i == 0 ? defaults : i < 7 ? cpu_presets::presets[i] : config.custom[i - 7];
                    if (cpu_presets::matches(v, current)) {
                        selected = i;
                        matched = true;
                        break;
                    }
                }
                if (!matched)
                    ui_status::show(panel, L"El plan activo no coincide con un perfil guardado");
                ready = true;
            } catch (...) {
                ui_status::show(panel, L"Parámetros de energía no disponibles");
            }
            SendMessageW(combo, CB_SETCURSEL, selected, 0);
            populate();
        }
        ShowWindow(panel, visible ? SW_SHOW : SW_HIDE);
        if (visible) {
            refresh_live();
            SetTimer(panel, live_timer, 2000, nullptr);
        } else
            KillTimer(panel, live_timer);
    }
};
}

#endif
