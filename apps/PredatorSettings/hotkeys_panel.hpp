#pragma once
#include "settings_model.hpp"
#include "hotkeys_host.hpp"
#include "settings_panel.hpp"
#include "dark_ui.hpp"
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/cards.hpp>
#include <nexus/ui/profiles_builder.hpp>
#endif
#include <GDIPredatorActiveCard.hpp>
#include "ui_status.hpp"
#include "predator/profiles.hpp"
#include "predator/wmi.hpp"
#include <thread>
#include <vector>
#include <array>
#include <optional>
#include <stdexcept>

namespace hotkeys_panel {
inline constexpr int gap = predator::settings::layout::vertical_gap;
inline constexpr int card_y = 19 + gap, select_y = card_y + hotkeys_model::layout::card_height + gap,
                     tiles_y = select_y + 17 + gap, cycle_y = tiles_y + 60 + gap,
                     checks_y = cycle_y + 23 + gap, eco_y = checks_y + 24 + gap;
inline constexpr int profile_card = 820, tile = 821, cycle = 826;
inline constexpr int eco_threshold_id = 841;
inline constexpr GUID source_guid = {
    0x5d3e9a59, 0xe9d5, 0x4b00, {0xa6, 0xbd, 0xff, 0x34, 0xff, 0x51, 0x65, 0x48}};
inline constexpr GUID percent_guid = {
    0xa7ad8041, 0xb45a, 0x4cae, {0x87, 0xa3, 0xee, 0xcb, 0xb4, 0x68, 0xa9, 0xe1}};

class Panel {
#ifdef PREDATOR_NEXUS_SHARED
    template<class T> friend void nexus::ui::build_profiles(T&);
#endif
    HWND parent{}, current{}, eco_threshold{};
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

    int px(int n) const {
        return MulDiv(n, dpi, 96);
    }

    HWND control(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int ht,
                 int id = 0, bool bold = false) {
        auto h = dark_ui::create_control(
            0, cls, text, WS_CHILD | WS_CLIPSIBLINGS | style, px(x), px(top + y), px(w), px(ht), parent,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (!h)
            throw std::runtime_error("Hotkeys control");
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(bold ? heading : font), TRUE);
        gdi_engine::attach_native_control(h, cls, style);
        controls.push_back(h);
        return h;
    }

    void enable(HWND h, bool v) {
        if ((IsWindowEnabled(h) != FALSE) != v)
            EnableWindow(h, v);
        InvalidateRect(h, nullptr, FALSE);
    }

    void error(const wchar_t *s) {
        ui_status::show(parent, s);
    }

    void sync() {
        if (!parent)
            return;
        for (unsigned i = 0; i < 5; ++i) {
            auto p = hotkeys_model::from_tile(i);
            auto bit = predator::profile_bit(p);
            enable(tiles[i], observed && (observed->available & bit) && !worker.joinable());
            const auto checked = (prefs.profiles & bit) ? BST_CHECKED : BST_UNCHECKED;
            if (SendMessageW(cycles[i], BM_GETCHECK, 0, 0) != checked)
                SendMessageW(cycles[i], BM_SETCHECK, checked, 0);
            const bool can_check = loaded && prefs.profiles != bit;
            if ((IsWindowEnabled(cycles[i]) != FALSE) != can_check)
                enable(cycles[i], can_check);
        }
        if (eco_threshold) {
            if ((IsWindowEnabled(eco_threshold) != FALSE) != loaded)
                EnableWindow(eco_threshold, loaded);
            if (SendMessageW(eco_threshold, CB_GETCURSEL, 0, 0) != prefs.eco_threshold)
                SendMessageW(eco_threshold, CB_SETCURSEL, prefs.eco_threshold, 0);
        }
        InvalidateRect(current, nullptr, FALSE);
    }

    void start_work(std::optional<predator::Profile> target = {}) {
        if (worker.joinable()) {
            pending = true;
            return;
        }
        result = {};
        worker = std::thread([this, target, previous = observed] {
            Result r;
            try {
                if (target) {
                    const bool changed = predator::set_profile(*target);
                    r.profile = previous;
                    if (r.profile) {
                        r.profile->current = *target;
                    }
                    if (changed)
                        r.changed = *target;
                } else
                    r.profile = predator::profile_status();
            } catch (...) {
                if (target) {
                    r.failed = true;
                    r.profile.reset();
                }
            }
            result = std::move(r);
        });
        sync();
    }

    void persist(hotkeys_model::Preferences p) {
        try {
            hotkeys_host::save(p);
            prefs = p;
        } catch (...) {
            error(L"No se pudieron guardar las preferencias de teclas especiales.");
        }
        sync();
    }

    void notifications(bool on) {
        if (on) {
            if (!source_notify)
                source_notify =
                    RegisterPowerSettingNotification(parent, &source_guid, DEVICE_NOTIFY_WINDOW_HANDLE);
            if (!percent_notify)
                percent_notify =
                    RegisterPowerSettingNotification(parent, &percent_guid, DEVICE_NOTIFY_WINDOW_HANDLE);
        } else {
            if (source_notify)
                UnregisterPowerSettingNotification(source_notify);
            if (percent_notify)
                UnregisterPowerSettingNotification(percent_notify);
            source_notify = percent_notify = nullptr;
        }
    }

public:
    ~Panel() {
        if (worker.joinable())
            worker.join();
    }

    void create(HWND h, HFONT f, HFONT title, HFONT values, HFONT battery, int d, int y) {
        parent = h;
        font = f;
        heading = title;
        value_font = values;
        battery_font = battery;
        dpi = d;
        top = y;
#ifdef PREDATOR_NEXUS_SHARED
        nexus::ui::build_profiles(*this);
#else
        control(L"STATIC", L"Perfiles de rendimiento", 0, 16, 0, 586, 19, 0, true);
        current = control(L"BUTTON", L"Perfil actual", BS_OWNERDRAW, 16, card_y, 586,
                          hotkeys_model::layout::card_height, profile_card);
        control(L"STATIC", L"Seleccionar perfil", 0, 16, select_y, 586, 17);
        for (unsigned i = 0; i < 5; ++i)
            tiles[i] = control(L"BUTTON", hotkeys_model::names[i], BS_OWNERDRAW | WS_TABSTOP,
                               16 + 118 * static_cast<int>(i), tiles_y, 114, 60, tile + static_cast<int>(i));
        control(L"STATIC", L"Ciclo de perfiles", 0, 40, cycle_y, 562, 23, 0, true);
        for (unsigned i = 0; i < 5; ++i)
            cycles[i] =
                control(L"BUTTON", hotkeys_model::names[i], BS_AUTOCHECKBOX | WS_TABSTOP,
                        16 + 118 * static_cast<int>(i), checks_y, 114, 24, cycle + static_cast<int>(i));
        control(L"STATIC", L"Eco automático (batería / USB-C PD)", 0, 16, eco_y + 4, 430, 22);
        eco_threshold = control(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 476, eco_y, 126,
                                220, eco_threshold_id);
        for (unsigned i = 0; i <= 100; ++i) {
            auto label = i ? std::to_wstring(i) + L" %" : std::wstring(L"Desactivado");
            SendMessageW(eco_threshold, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
#endif
    }

    int height() const {
        return eco_y + 30 + gap;
    }

    void show(bool on) {
        bool entering = on && !shown;
        shown = on;
        for (auto h : controls)
            ShowWindow(h, on ? SW_SHOW : SW_HIDE);
        notifications(on && window_visible && !IsIconic(parent));
        if (!on) {
            pending = false;
            InvalidateRect(parent, nullptr, TRUE);
            return;
        }
        if (entering) {
            try {
                prefs = hotkeys_host::load();
                loaded = true;
            } catch (...) {
                loaded = false;
            }
            observed.reset();
            sync();
            start_work();
        } else
            sync();
        InvalidateRect(parent, nullptr, TRUE);
    }

    void visible(bool on) {
        bool restored = on && !window_visible;
        window_visible = on;
        notifications(shown && on);
        if (shown && restored)
            refresh();
    }

    void paint(HDC dc) {
        if (shown)
            gdi_engine::draw_predator(dc, px(25), px(top + cycle_y + 10), px(16),
                                      gdi_engine::PredatorGlyph::ActionRepeat, dark_ui::fg, dark_ui::bg);
    }

    bool draw(const DRAWITEMSTRUCT &d) {
        int id = static_cast<int>(d.CtlID);
        if (id == profile_card) {
            gdi_engine::PredatorActiveCardData data;
            std::array<std::wstring, 3> vals{L"—", L"—", L"—"};
            if (observed) {
                data.profile = 4 - static_cast<int>(observed->current);
                auto source = observed->source;
                data.source = source == predator::PowerSource::Battery ? gdi_engine::CardPowerSource::Battery
                              : source == predator::PowerSource::UsbPd ? gdi_engine::CardPowerSource::UsbPd
                                                                       : gdi_engine::CardPowerSource::AC;
                data.source_name = predator::power_source_name(source);
                data.battery_percent = observed->battery;
                const auto power = hotkeys_model::power_card(observed->current, source);
                if (power.pl1)
                    vals[0] = std::to_wstring(*power.pl1) + L" W";
                if (power.pl2)
                    vals[1] = std::to_wstring(*power.pl2) + L" W";
                if (power.gpu_min && power.gpu_max) {
                    const auto lo = *power.gpu_min, hi = *power.gpu_max;
                    if (lo == hi)
                        vals[2] = std::to_wstring(static_cast<unsigned>(lo)) + L" W";
                    else {
                        wchar_t range[48]{};
                        std::swprintf(range, 48, L"%.1f–%.1f W", lo, hi);
                        vals[2] = range;
                    }
                }
            }
            data.pl1 = vals[0].c_str();
            data.pl2 = vals[1].c_str();
            data.gpu_reference = vals[2].c_str();
            gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
                gdi_engine::paint_predator_active_card(item.hDC, item.rcItem, dpi,
                                                       dark_ui::dark_mode
                                                           ? gdi_engine::theme_for_window(item.hwndItem)
                                                           : gdi_engine::predator_active_card_light_theme(),
                                                       font, value_font, battery_font, data);
            });
            return true;
        }
        if (id >= tile && id < tile + 5) {
            unsigned i = static_cast<unsigned>(id - tile);
#ifdef PREDATOR_NEXUS_SHARED
            nexus::ui::profile_tile(d,static_cast<int>(i),observed && observed->current==hotkeys_model::from_tile(i));
#else
            gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
                gdi_engine::draw_profile_tile(item, static_cast<int>(i),
                                              observed && observed->current == hotkeys_model::from_tile(i));
            });
#endif
            return true;
        }
        return false;
    }

    bool command(int id, int code) {
        if (!shown)
            return false;
        if (id == eco_threshold_id) {
            if (code == CBN_SELCHANGE && loaded) {
                auto n = SendMessageW(eco_threshold, CB_GETCURSEL, 0, 0);
                if (n >= 0 && n <= 100) {
                    auto p = prefs;
                    p.eco_threshold = static_cast<unsigned>(n);
                    persist(p);
                }
            }
            return true;
        }
        if (id < profile_card || id >= cycle + 5)
            return false;
        if (code != BN_CLICKED)
            return true;
        if (id >= tile && id < tile + 5 && observed && !worker.joinable()) {
            auto p = hotkeys_model::from_tile(id - tile);
            if (p != observed->current && (observed->available & predator::profile_bit(p)))
                start_work(p);
            return true;
        }
        if (!loaded)
            return true;
        auto p = prefs;
        if (id >= cycle && id < cycle + 5) {
            p.profiles ^= predator::profile_bit(hotkeys_model::from_tile(id - cycle));
            if (!p.profiles) {
                sync();
                return true;
            }
            persist(p);
        }
        return true;
    }

    void refresh() {
        if (shown && window_visible && !IsIconic(parent))
            start_work();
    }

    void state_changed() {
        if (shown)
            sync();
    }

    HANDLE worker_handle() noexcept {
        return worker.joinable() ? worker.native_handle() : nullptr;
    }

    void done() {
        if (!worker.joinable())
            return;
        worker.join();
        auto r = std::move(result);
        result = {};
        observed = r.profile;
        if (r.changed)
            hotkeys_host::notify_profile(*r.changed);
        if (shown) {
            sync();
            if (r.failed)
                error(L"No se pudo confirmar el ajuste solicitado.");
        }
        bool again = pending;
        pending = false;
        if (shown && window_visible && again && !IsIconic(parent))
            start_work();
    }

    void join_for_shutdown() {
        if (worker.joinable()) {
            worker.join();
            if (result.changed)
                hotkeys_host::notify_profile(*result.changed);
        }
        result = {};
    }

    void close() {
        notifications(false);
        shown = false;
        pending = false;
    }
};
}
