#pragma once
// Texto, icono y color de cada opción; el índice en la lista es el valor guardado.
#include "modes_model.hpp"
#include "cpu/energy/profile_icons.hpp"
#include <GDIDropdown.hpp>
#include <vector>

namespace modes {
using gdi_engine::NoticeKind;
struct Option {
    const wchar_t *text;
    gdi_engine::DropdownIconPainter icon;
    NoticeKind tone;
};

template <gdi_engine::Glyph G>
void glyph_icon(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
    gdi_engine::draw(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, r.right - r.left, G, ink, paper);
}

inline constexpr Option keep{L"No cambiar", nullptr, NoticeKind::Inactive};

// Sin Hz: depende de las frecuencias de la pantalla.
inline std::vector<Option> options(unsigned field) {
    using dark_ui::PG;
    using dark_ui::predator_action_icon;
    constexpr auto ok = NoticeKind::Success, info = NoticeKind::Info, warn = NoticeKind::Warning,
                   hot = NoticeKind::Error;
    std::vector<Option> list{keep};
    if (field == modes_model::Profile)
        list.insert(list.end(), {{L"Eco", predator_action_icon<PG::ProfileEco>, ok},
                                 {L"Silencioso", predator_action_icon<PG::ProfileSilent>, ok},
                                 {L"Equilibrado", predator_action_icon<PG::ProfileBalanced>, info},
                                 {L"Rendimiento", predator_action_icon<PG::ProfilePerformance>, warn},
                                 {L"Turbo", predator_action_icon<PG::ProfileTurbo>, hot}});
    else if (field == modes_model::Cooling)
        list.insert(list.end(), {{L"Automático", predator_action_icon<PG::CoolingAuto>, info},
                                 {L"Máximo", predator_action_icon<PG::CoolingMax>, hot},
                                 {L"Personalizado", predator_action_icon<PG::CoolingManual>, warn},
                                 {L"Térmico", predator_action_icon<PG::CoolingThermal>, ok}});
    else if (field == modes_model::Cpu) {
        // Verde en los planes de ahorro y ámbar en los de rendimiento.
        constexpr NoticeKind tones[] = {info, ok, ok, ok, info, warn, warn, info, info};
        for (unsigned i = 0; i < cpu_presets::current_plan; ++i)
            list.push_back({cpu_presets::names[i], cpu_energy::profile_icons[i], tones[i]});
    } else if (field == modes_model::Lights)
        list.insert(list.end(), {{L"Encendida", predator_action_icon<PG::ModuleLighting>, warn},
                                 {L"Apagada", predator_action_icon<PG::ModuleLighting>, NoticeKind::Inactive}});
    return list;
}
} // namespace modes
