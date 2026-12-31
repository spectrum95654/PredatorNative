#pragma once
#include "cpu/cpu_presets.hpp"
#include "ui/dark_ui.hpp"
#include <iterator>

namespace cpu_energy {
// Un icono por perfil, en el orden de cpu_presets::names; el último es "Plan actual".
inline constexpr gdi_engine::DropdownIconPainter profile_icons[] = {
    dark_ui::predator_action_icon<dark_ui::PG::ActionReset>,        // Predeterminado de Windows
    dark_ui::predator_action_icon<dark_ui::PG::ExtraUsbPd>,         // Powerbank
    dark_ui::predator_action_icon<dark_ui::PG::LevelLowest>,        // Ahorro máximo
    dark_ui::predator_action_icon<dark_ui::PG::LevelLow>,           // Eficiencia
    dark_ui::predator_action_icon<dark_ui::PG::LevelMedium>,        // Equilibrado
    dark_ui::predator_action_icon<dark_ui::PG::LevelHigh>,          // Rendimiento
    dark_ui::predator_action_icon<dark_ui::PG::LevelHighest>,       // Máximo rendimiento
    dark_ui::predator_action_icon<dark_ui::PG::ActionGear>,         // Personalizado 1
    dark_ui::predator_action_icon<dark_ui::PG::ActionGear>,         // Personalizado 2
    dark_ui::predator_action_icon<dark_ui::PG::ModuleCpuPower>};    // Plan actual
static_assert(std::size(profile_icons) == cpu_presets::current_plan + 1);
} // namespace cpu_energy
