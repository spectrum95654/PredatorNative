// Iconos del estado de Perfiles, Refrigeración, Iluminación y Energía CPU junto a los vatios.
#include "controls_panel.hpp"
#include "app/lighting/effect_icons.hpp"
#include "cpu/energy/profile_icons.hpp"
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
        state.lights_off = saved.lighting.muted;
        state.effect = saved.lighting.devices[0].active; // Teclado.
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

// Va encima de la zona vacía de las etiquetas de fuente y vatios, sin cambiar sus cajas.
// Sin SS_NOTIFY: no recibe el mouse ni muestra avisos.
void Panel::create_modules() {
    module_strip = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SS_OWNERDRAW,
                                   px(298), px(72), px(80), px(20), panel,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(module_id)),
                                   GetModuleHandleW(nullptr), nullptr);
    if (!module_strip)
        throw std::runtime_error("Controls module state");
    SetWindowPos(module_strip, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Panel::show_modules() {
    modules = sample.modules; // Copia propia: la tarea vuelve a escribir en sample.
    InvalidateRect(module_strip, nullptr, FALSE);
    show_active_mode();
}

// Un icono fijo por módulo; si no se pudo leer, su hueco queda vacío.
void Panel::draw_module_state(const DRAWITEMSTRUCT &item) {
    using dark_ui::PG;
    const auto theme = gdi_engine::theme_for_window(panel);
    gdi_engine::fill(item.hDC, item.rcItem, theme.surface);
    const auto draw = [&](int slot, PG glyph, COLORREF ink) {
        gdi_engine::draw_predator(item.hDC, item.rcItem.left + px(7 + 22 * slot), item.rcItem.top + px(8),
                                  px(14), glyph, ink, theme.surface);
    };
    if (modules.profile) {
        constexpr PG icons[]{PG::ProfileTurbo, PG::ProfilePerformance, PG::ProfileBalanced, PG::ProfileSilent,
                             PG::ProfileEco};
        if (const auto i = static_cast<unsigned>(*modules.profile); i < 5)
            draw(0, icons[i], theme.text);
    }
    if (modules.thermal)
        draw(1, PG::CoolingThermal, theme.text);
    else if (modules.cooling) {
        constexpr PG icons[]{PG::CoolingAuto, PG::CoolingMax, PG::CoolingManual};
        draw(1, icons[static_cast<unsigned>(*modules.cooling)], theme.text);
    }
    if (modules.lights_off && modules.effect) {
        // Icono del efecto del teclado; atenuado con las luces apagadas.
        for (std::size_t i = 0; i < rgb::effects.size(); ++i)
            if (rgb::effects[i] == *modules.effect)
                gdi_engine::draw(item.hDC, item.rcItem.left + px(51), item.rcItem.top + px(8), px(14),
                                 effect_icons[i], *modules.lights_off ? theme.muted : theme.text,
                                 theme.surface);
    }
    if (modules.energy && *modules.energy <= cpu_presets::current_plan) {
        // El mismo icono que el perfil tiene en Energía CPU.
        const int left = item.rcItem.left + px(66), top = item.rcItem.top + px(1);
        cpu_energy::profile_icons[*modules.energy](item.hDC, {left, top, left + px(14), top + px(14)},
                                                   theme.text, theme.surface);
    }
}
}
