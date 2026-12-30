#include "hotkeys_panel.hpp"
#include "turbo_oc/turbo_oc_logic.hpp"

namespace hotkeys_panel {

int Panel::px(int n) const {
    return MulDiv(n, dpi, 96);
}

HWND Panel::control(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int ht,
             int id, bool bold) {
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

void Panel::enable(HWND h, bool v) {
    if ((IsWindowEnabled(h) != FALSE) != v)
        EnableWindow(h, v);
    InvalidateRect(h, nullptr, FALSE);
}

void Panel::error(const wchar_t *s) {
    ui_status::show(parent, s);
}

void Panel::sync() {
    if (!parent)
        return;
    for (unsigned i = 0; i < 5; ++i) {
        auto p = hotkeys_model::from_tile(i);
        auto bit = predator::profile_bit(p);
        enable(tiles[i], observed && (observed->available & bit) && !worker.joinable());
        gdi_engine::ActionPresentation look;
        look.custom_glyph = gdi_engine::Glyph::Refresh;
        look.selected = (prefs.profiles & bit) != 0;
        look.layout.icon_size = 14;
        look.layout.padding = 3;
        gdi_engine::set_action_presentation(cycles[i], look);
        gdi_engine::set_native_enabled(cycles[i], loaded && prefs.profiles != bit);
    }
    enable(eco_threshold, loaded);
    SendMessageW(eco_threshold, TBM_SETPOS, TRUE, prefs.eco_threshold ? prefs.eco_threshold - 29 : 0);
    eco_text(prefs.eco_threshold);
    enable(ac_combo, loaded);
    enable(battery_combo, loaded);
    SendMessageW(ac_combo, CB_SETCURSEL, prefs.ac_profile, 0);
    SendMessageW(battery_combo, CB_SETCURSEL, prefs.battery_profile, 0);
    enable(turbo_switch, loaded);
    InvalidateRect(current, nullptr, FALSE);
}

void Panel::eco_text(unsigned n) {
    const auto text = L"Eco automático (batería / USB-C PD): " +
                      (n ? std::to_wstring(n) + L" %" : std::wstring(L"desactivado"));
    SetWindowTextW(eco_label, text.c_str());
    InvalidateRect(eco_label, nullptr, TRUE);
}

bool Panel::scroll(HWND slider, int code) {
    if (!shown || slider != eco_threshold)
        return false;
    const auto pos = static_cast<unsigned>(SendMessageW(slider, TBM_GETPOS, 0, 0));
    const unsigned threshold = pos ? pos + 29 : 0;
    eco_text(threshold);
    if (code != TB_THUMBTRACK && loaded && threshold != prefs.eco_threshold) {
        auto p = prefs;
        p.eco_threshold = threshold;
        persist(p);
    }
    return true;
}

void Panel::start_work(std::optional<predator::Profile> target) {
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

void Panel::persist(hotkeys_model::Preferences p) {
    try {
        hotkeys_host::save(p);
        prefs = p;
    } catch (...) {
        error(L"No se pudieron guardar las preferencias de teclas especiales.");
    }
    sync();
}

void Panel::notifications(bool on) {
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

Panel::~Panel() {
    if (worker.joinable())
        worker.join();
}

void Panel::create(HWND h, HFONT f, HFONT title, HFONT values, HFONT battery, int d, int y) {
    parent = h;
    font = f;
    heading = title;
    value_font = values;
    battery_font = battery;
    dpi = d;
    top = y;
    control(L"STATIC", L"Perfiles de rendimiento", 0, 38, 0, 564, 19, 0, true);
    current = control(L"BUTTON", L"Perfil actual", BS_OWNERDRAW, 16, card_y, 586,
                      hotkeys_model::layout::card_height, profile_card);
    control(L"STATIC", L"Seleccionar perfil · Ciclo: los que recorre la tecla", 0, 38, select_y, 564, 18);
    for (unsigned i = 0; i < 5; ++i)
        tiles[i] = control(L"BUTTON", hotkeys_model::names[i], BS_OWNERDRAW | WS_TABSTOP,
                           16 + 118 * static_cast<int>(i), tiles_y, 114, 60, tile + static_cast<int>(i));
    for (unsigned i = 0; i < 5; ++i) {
        cycles[i] = gdi_engine::create_action_button(parent, cycle + static_cast<int>(i), L"Ciclo", {});
        if (!cycles[i])
            throw std::runtime_error("Hotkeys control");
        SetWindowPos(cycles[i], nullptr, px(16 + 118 * static_cast<int>(i)), px(top + checks_y), px(114), px(26),
                     SWP_NOZORDER);
        SendMessageW(cycles[i], WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        controls.push_back(cycles[i]);
    }
    control(L"STATIC", L"Con cargador", 0, 38, source_label_y, 267, 18);
    control(L"STATIC", L"En batería / USB-C PD", 0, 335, source_label_y, 267, 18);
    ac_combo = control(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 16, source_y, 289, 200, ac_profile_id);
    battery_combo =
        control(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 313, source_y, 289, 200, battery_profile_id);
    for (auto combo : {ac_combo, battery_combo}) {
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"No cambiar"));
        for (unsigned i = 0; i < (combo == ac_combo ? 5u : 3u); ++i)
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(hotkeys_model::names[i]));
    }
    eco_label = control(L"STATIC", L"Eco automático", 0, 38, eco_y + 6, 306, 18);
    // Position 0 disables it; 1 to 71 stand for 30 % to 100 %.
    eco_threshold = control(TRACKBAR_CLASSW, L"Eco automático", TBS_HORZ | TBS_NOTICKS | WS_TABSTOP, 350, eco_y,
                            252, 30, eco_threshold_id);
    SendMessageW(eco_threshold, TBM_SETRANGE, TRUE, MAKELPARAM(0, 71));
    SendMessageW(eco_threshold, TBM_SETPAGESIZE, 0, 5);
    // El texto visible se dibuja en paint(); este queda para los lectores de pantalla.
    turbo_switch = control(L"BUTTON", L"Overclock GPU en Turbo", BS_OWNERDRAW | WS_TABSTOP, 562, turbo_y + 2,
                           40, 26, turbo_oc_id);
}

int Panel::height() const {
    return turbo_y + 30 + gap;
}

void Panel::show(bool on) {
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

void Panel::visible(bool on) {
    bool restored = on && !window_visible;
    window_visible = on;
    notifications(shown && on);
    if (shown && restored)
        refresh();
}

void Panel::paint(HDC dc) {
    if (!shown)
        return;
    // One icon in front of each row title, centred on its text.
    const auto icon = [&](int x, int y, gdi_engine::Glyph glyph) {
        gdi_engine::draw(dc, px(x), px(top + y), px(16), glyph, dark_ui::fg, dark_ui::bg);
    };
    const auto predator_icon = [&](int x, int y, gdi_engine::PredatorGlyph glyph) {
        gdi_engine::draw_predator(dc, px(x), px(top + y), px(16), glyph, dark_ui::fg, dark_ui::bg);
    };
    predator_icon(25, 9, gdi_engine::PredatorGlyph::ModuleProfiles);
    icon(25, select_y + 9, gdi_engine::Glyph::Gauge);
    predator_icon(25, source_label_y + 9, gdi_engine::PredatorGlyph::ExtraAcPlug);
    predator_icon(322, source_label_y + 9, gdi_engine::PredatorGlyph::ActionBattery);
    icon(25, eco_y + 15, gdi_engine::Glyph::Leaf);
    predator_icon(25, turbo_y + 15, gdi_engine::PredatorGlyph::PowerGpu);
    const auto values = L"GPU +" + std::to_wstring(turbo_oc::core_mhz) + L" · VRAM +" +
                        std::to_wstring(turbo_oc::memory_mhz) + L" MHz";
    const auto old_font = SelectObject(dc, font);
    const int old_mode = SetBkMode(dc, TRANSPARENT);
    const COLORREF old_color = SetTextColor(dc, dark_ui::fg);
    constexpr UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
    RECT area{px(38), px(top + turbo_y), px(550), px(top + turbo_y + 30)}, size = area;
    DrawTextW(dc, L"Overclock GPU en Turbo", -1, &size, flags | DT_CALCRECT);
    DrawTextW(dc, L"Overclock GPU en Turbo", -1, &area, flags);
    area.left = size.right + px(10);
    SetTextColor(dc, dark_ui::theme.muted);
    DrawTextW(dc, values.c_str(), -1, &area, flags);
    SetTextColor(dc, old_color);
    SetBkMode(dc, old_mode);
    SelectObject(dc, old_font);
}

bool Panel::draw(const DRAWITEMSTRUCT &d) {
    int id = static_cast<int>(d.CtlID);
    if (id == turbo_oc_id) {
        gdi_engine::paint_host_toggle(d, prefs.turbo_oc, loaded);
        return true;
    }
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
        gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
            gdi_engine::draw_profile_tile(item, static_cast<int>(i),
                                          observed && observed->current == hotkeys_model::from_tile(i));
        });
        return true;
    }
    return false;
}

bool Panel::command(int id, int code) {
    if (!shown)
        return false;
    if (id == ac_profile_id || id == battery_profile_id) {
        if (code == CBN_SELCHANGE && loaded) {
            const bool ac = id == ac_profile_id;
            const auto n = SendMessageW(ac ? ac_combo : battery_combo, CB_GETCURSEL, 0, 0);
            if (n >= 0) {
                auto p = prefs;
                (ac ? p.ac_profile : p.battery_profile) = static_cast<unsigned>(n);
                persist(p);
            }
        }
        return true;
    }
    if (id == eco_threshold_id)
        return true;
    if (id == turbo_oc_id) {
        if (code == BN_CLICKED && loaded) {
            auto p = prefs;
            p.turbo_oc = !p.turbo_oc;
            persist(p);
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

void Panel::refresh() {
    if (shown && window_visible && !IsIconic(parent))
        start_work();
}

void Panel::state_changed() {
    if (shown)
        sync();
}

HANDLE Panel::worker_handle() noexcept {
    return worker.joinable() ? worker.native_handle() : nullptr;
}

void Panel::done() {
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

void Panel::join_for_shutdown() {
    if (worker.joinable()) {
        worker.join();
        if (result.changed)
            hotkeys_host::notify_profile(*result.changed);
    }
    result = {};
}

void Panel::close() {
    notifications(false);
    shown = false;
    pending = false;
}
}
