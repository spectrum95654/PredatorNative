// Estado actual de Perfiles, Refrigeración, Iluminación y Energía CPU junto a los vatios.
#include "controls_panel.hpp"
#include "cooling/thermal/thermal_panel.hpp"
#include "cpu/cpu_energy.hpp"
#include "predator/power/fans.hpp"

namespace controls_panel {

// Se ejecuta en la tarea de telemetría. El perfil llega con la lectura de la fuente.
ModuleState read_module_state() noexcept {
    ModuleState state;
    try {
        state.thermal = thermal_panel::active();
        if (!state.thermal)
            state.cooling = predator::cooling::mode(predator::read_fans().behavior);
    } catch (...) {}
    try {
        const auto saved = preferences_store::load();
        state.muted = saved.lighting.muted;
        state.effect = saved.lighting.devices[0].active;
        const auto scheme = cpu_energy::active();
        const auto current = cpu_energy::read(scheme, false);
        std::optional<cpu_presets::Values> defaults;
        try {
            defaults = cpu_energy::read(scheme, true);
        } catch (...) {}
        state.energy = cpu_presets::match_profile(current, saved.cpu.selected,
                                                  defaults ? &*defaults : nullptr, saved.cpu.custom);
    } catch (...) {}
    return state;
}

void Panel::create_modules() {
    for (int i = 0; i < module_count; ++i) {
        chips[i].window = CreateWindowExW(
            0, L"STATIC", L"", WS_CHILD | WS_CLIPSIBLINGS | SS_OWNERDRAW | SS_NOTIFY, 0, px(72), 0, px(20),
            panel, reinterpret_cast<HMENU>(static_cast<INT_PTR>(module_id + i)), GetModuleHandleW(nullptr),
            nullptr);
        if (!chips[i].window)
            throw std::runtime_error("Controls module state");
    }
}

// Cada indicador conserva su icono. El texto entra por prioridad si hay sitio; el aviso siempre lo dice.
void Panel::show_modules() {
    using dark_ui::PG;
    const auto &m = sample.modules;
    std::array<std::wstring, module_count> text, tip;
    std::array<PG, module_count> glyph{PG::ProfileBalanced, PG::CoolingAuto, PG::RgbDeviceKeyboard,
                                       PG::ModuleCpuPower};
    if (m.profile) {
        constexpr PG icons[]{PG::ProfileTurbo, PG::ProfilePerformance, PG::ProfileBalanced, PG::ProfileSilent,
                             PG::ProfileEco};
        const auto i = static_cast<unsigned>(*m.profile);
        if (i < 5) {
            glyph[0] = icons[i];
            text[0] = predator::profile_name(*m.profile);
            tip[0] = L"Perfil actual: " + text[0];
        }
    }
    if (m.thermal || m.cooling) {
        constexpr PG icons[]{PG::CoolingAuto, PG::CoolingMax, PG::CoolingManual, PG::CoolingThermal};
        constexpr const wchar_t *names[]{L"Auto", L"Máximo", L"Manual", L"Térmico"};
        const auto i = m.thermal ? 3u : static_cast<unsigned>(*m.cooling);
        glyph[1] = icons[i];
        text[1] = names[i];
        tip[1] = L"Refrigeración: " + text[1];
    }
    bool lights_off = false;
    if (m.muted) {
        lights_off = *m.muted;
        tip[2] = lights_off ? L"Iluminación: apagada" : L"Iluminación: encendida";
        if (lights_off)
            text[2] = L"Off";
        else if (m.effect)
            for (std::size_t i = 0; i < rgb::effects.size(); ++i)
                if (rgb::effects[i] == *m.effect)
                    tip[2] += std::wstring(L" · ") + rgb::effect_names[i];
    }
    if (m.energy) {
        text[3] = *m.energy < cpu_presets::current_plan ? cpu_presets::names[*m.energy] : L"Plan actual";
        tip[3] = L"Energía CPU: " + text[3];
        if (*m.energy == 0)
            text[3] = L"Windows";
    }

    const int left = px(122), right = px(384), icon = px(14), space = px(3), gap = px(7);
    std::array<int, module_count> width{};
    int visible = 0;
    for (const auto &value : tip)
        visible += !value.empty();
    int free = right - left - visible * icon - (visible > 1 ? (visible - 1) * gap : 0);
    if (HDC dc = GetDC(panel)) {
        const auto old = SelectObject(dc, font);
        for (int i : {0, 3, 1, 2}) {
            if (text[i].empty())
                continue;
            SIZE size{};
            GetTextExtentPoint32W(dc, text[i].c_str(), static_cast<int>(text[i].size()), &size);
            const int wanted = size.cx + px(2);
            if (wanted + space <= free) {
                width[i] = wanted;
                free -= wanted + space;
            } else if (i == 3 && free > space + px(24)) {
                width[i] = free - space; // Termina en puntos suspensivos.
                free = 0;
            }
        }
        SelectObject(dc, old);
        ReleaseDC(panel, dc);
    }

    int total = 0;
    for (int i = 0; i < module_count; ++i)
        if (!tip[i].empty())
            total += icon + (width[i] ? space + width[i] : 0) + (total ? gap : 0);
    int x = right - total; // Pegados a la izquierda de los vatios.
    for (int i = 0; i < module_count; ++i) {
        auto &chip = chips[i];
        const bool dim = i == 2 && lights_off;
        const std::wstring shown_text = width[i] ? text[i] : L"";
        const bool changed = chip.tip != tip[i] || chip.text != shown_text || chip.glyph != glyph[i] ||
                             chip.dim != dim;
        chip.text = shown_text;
        chip.glyph = glyph[i];
        chip.dim = dim;
        if (tip[i].empty()) {
            chip.tip.clear();
            ShowWindow(chip.window, SW_HIDE);
            continue;
        }
        const int w = icon + (width[i] ? space + width[i] : 0);
        SetWindowPos(chip.window, nullptr, x, px(72), w, px(20), SWP_NOZORDER | SWP_NOACTIVATE);
        x += w + gap;
        if (changed) {
            chip.tip = tip[i];
            set(chip.window, tip[i]); // Nombre accesible; el dibujo es propio.
            gdi_engine::set_gdi_engine_tooltip(chip.window, tip[i].c_str());
            InvalidateRect(chip.window, nullptr, FALSE);
        }
        ShowWindow(chip.window, SW_SHOWNA);
    }
}

void Panel::draw_module_state(const DRAWITEMSTRUCT &item) {
    const auto &chip = chips[item.CtlID - module_id];
    const auto theme = gdi_engine::theme_for_window(panel);
    gdi_engine::fill(item.hDC, item.rcItem, theme.surface);
    const int icon = px(14);
    gdi_engine::draw_predator(item.hDC, item.rcItem.left + icon / 2, item.rcItem.top + px(8), icon,
                              chip.glyph, chip.dim ? theme.muted : theme.text, theme.surface);
    RECT r = item.rcItem;
    r.left += icon + px(3);
    if (chip.text.empty() || r.right <= r.left)
        return;
    const auto old = SelectObject(item.hDC, font);
    SetBkMode(item.hDC, TRANSPARENT);
    SetTextColor(item.hDC, theme.muted);
    DrawTextW(item.hDC, chip.text.c_str(), -1, &r, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(item.hDC, old);
}
}
