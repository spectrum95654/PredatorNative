// Fila "Modos": tres botones que aplican el modo y el engranaje que los ajusta.
#include "controls_panel.hpp"
#include "modes/modes_apply.hpp"
#include "modes/modes_editor.hpp"
#include "modes/modes_options.hpp"

namespace controls_panel {
namespace {
using modes_model::count;
}

void Panel::create_modes() {
    mode_label = label(L"Modos", 18, modes_y + 5, 50);
    for (unsigned i = 0; i < count; ++i)
        mode_button[i] = button(modes_model::names[i], mode_id + static_cast<int>(i),
                                72 + static_cast<int>(i) * 168, modes_y, 160);
    mode_gear = button(L"Ajustar modos", mode_gear_id, 570, modes_y, 32, gdi_engine::Glyph::Count,
                       dark_ui::predator_action_icon<dark_ui::PG::ActionGear>, 30, true);
    load_modes();
    show_active_mode();
}

void Panel::load_modes() noexcept {
    try {
        modes_config = preferences_store::load().modes;
    } catch (...) {
        modes_config = modes_model::defaults;
    }
}

// Queda marcado el modo que coincide con lo que tiene ahora el equipo.
void Panel::show_active_mode() {
    modes_model::State state;
    if (modules.profile)
        state[modes_model::Profile] = 5 - static_cast<unsigned>(*modules.profile);
    if (modules.thermal)
        state[modes_model::Cooling] = 4;
    else if (modules.cooling)
        state[modes_model::Cooling] = static_cast<unsigned>(*modules.cooling) + 1;
    if (modules.energy)
        state[modes_model::Cpu] = *modules.energy + 1;
    if (modules.lights_off)
        state[modes_model::Lights] = *modules.lights_off ? 2 : 1;
    int active = -1;
    for (unsigned i = 0; i < count; ++i)
        if (modes_model::matches(modes_config[i], state) && (active < 0 || static_cast<int>(i) == mode_last))
            active = static_cast<int>(i);

    using dark_ui::PG;
    constexpr gdi_engine::ActionIconPainter icons[] = {dark_ui::predator_action_icon<PG::ProfileTurbo>,
                                                       modes::glyph_icon<gdi_engine::Glyph::System>,
                                                       modes::glyph_icon<gdi_engine::Glyph::NightLight>};
    constexpr modes::NoticeKind tones[] = {modes::NoticeKind::Warning, modes::NoticeKind::Info,
                                           modes::NoticeKind::Success};
    const auto theme = gdi_engine::theme_for_window(panel);
    for (unsigned i = 0; i < count; ++i) {
        gdi_engine::ActionPresentation p;
        p.painter = icons[i];
        p.layout.icon_size = 16;
        p.layout.padding = 4;
        p.icon_color = gdi_engine::notice_ink(theme, tones[i]);
        p.selected = static_cast<int>(i) == active;
        p.loading = static_cast<int>(i) == mode_running;
        gdi_engine::set_action_presentation(mode_button[i], p);
    }
}

void Panel::apply_mode(unsigned index) {
    if (index >= count || mode_worker.joinable())
        return;
    load_modes();
    const auto mode = modes_config[index];
    // La iluminación la cambia la ventana principal, que es la dueña de esa configuración.
    if (const auto lights = mode[modes_model::Lights])
        SendMessageW(parent, mode_lights_message, lights == 2, 0);
    mode_running = static_cast<int>(index);
    show_active_mode();
    const HWND target = panel;
    try {
        mode_worker = std::thread([this, target, mode] {
            mode_failed = modes::apply(mode);
            PostMessageW(target, mode_done, 0, 0);
        });
    } catch (...) {
        mode_running = -1;
        show_active_mode();
        throw;
    }
}

void Panel::finish_mode() {
    if (!mode_worker.joinable())
        return;
    mode_worker.join();
    mode_last = mode_running;
    mode_running = -1;
    if (mode_failed)
        ui_status::show(parent, modes::failure_text(mode_failed).c_str());
    show_active_mode();
    if (!shown)
        return;
    request(true);
    if (!rates.empty())
        refresh_display(false);
}

void Panel::edit_modes() {
    modes_editor::show(mode_gear, font);
    load_modes();
    show_active_mode();
}
} // namespace controls_panel
