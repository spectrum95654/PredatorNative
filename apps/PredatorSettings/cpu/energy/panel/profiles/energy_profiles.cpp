#include "../../../cpu_energy.hpp"

namespace cpu_energy {
namespace {

// Un icono por perfil, en el orden de cpu_presets::names; el último es "Plan actual".
using dark_ui::PG;
constexpr gdi_engine::DropdownIconPainter profile_icons[] = {
    dark_ui::predator_action_icon<PG::ActionReset>,        // Predeterminado de Windows
    dark_ui::predator_action_icon<PG::ExtraUsbPd>,         // Powerbank
    dark_ui::predator_action_icon<PG::LevelLowest>,        // Ahorro máximo
    dark_ui::predator_action_icon<PG::LevelLow>,           // Eficiencia
    dark_ui::predator_action_icon<PG::LevelMedium>,        // Equilibrado
    dark_ui::predator_action_icon<PG::LevelHigh>,          // Rendimiento
    dark_ui::predator_action_icon<PG::LevelHighest>,       // Máximo rendimiento
    dark_ui::predator_action_icon<PG::ActionGear>,         // Personalizado 1
    dark_ui::predator_action_icon<PG::ActionGear>,         // Personalizado 2
    dark_ui::predator_action_icon<PG::ModuleCpuPower>};    // Plan actual
static_assert(std::size(profile_icons) == cpu_presets::current_plan + 1);
} // namespace

// Reads preferences and the active plan each time the tab becomes visible.
void Panel::load() {
    capture();
    ready = false;
    defaults_valid = false;
    current_valid = false;
    try {
        const auto loaded = preferences_store::load().cpu;
        // A profile changed outside the panel (import) replaces its draft.
        for (unsigned i = 0; i < 2; ++i)
            if (!cpu_presets::matches(loaded.custom[i], config.custom[i]))
                drafts[i].reset();
        config = loaded;
        auto scheme = active();
        current = read(scheme, false);
        current_valid = true;
        try {
            defaults = read(scheme, true);
            defaults_valid = true;
        } catch (...) {}
        if (!custom() || !unapplied(selected - 7))
            selected = cpu_presets::match_profile(current, config.selected,
                                                  defaults_valid ? &defaults : nullptr, config.custom);
        ready = true;
    } catch (...) {
        selected = config.selected;
        ui_status::show(panel, L"Parámetros de energía no disponibles");
    }
    refresh_names();
    populate();
}

// Rebuilds the list: unapplied mark and "Plan actual" only while nothing matches.
void Panel::refresh_names() {
    const bool unmatched =
        current_valid && cpu_presets::match_profile(current, config.selected,
                                                    defaults_valid ? &defaults : nullptr,
                                                    config.custom) == cpu_presets::current_plan;
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    for (unsigned i = 0; i < 9; ++i) {
        std::wstring name = cpu_presets::names[i];
        if (i >= 7 && unapplied(i - 7))
            name += L" · sin aplicar";
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
    }
    if (unmatched || selected == cpu_presets::current_plan)
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Plan actual"));
    const int listed = static_cast<int>(SendMessageW(combo, CB_GETCOUNT, 0, 0));
    for (int i = 0; i < listed; ++i)
        gdi_engine::set_dropdown_item_icon(combo, i, profile_icons[i]);
    SendMessageW(combo, CB_SETCURSEL, selected, 0);
    InvalidateRect(combo, nullptr, TRUE);
}

void Panel::copy_from() {
    std::array<gdi_engine::PopupItem, 10> items{};
    int count = 0;
    auto add_item = [&](unsigned profile, const wchar_t *text) {
        items[count].id = profile + 1;
        items[count].icon = profile_icons[profile];
        items[count++].text = text;
    };
    if (current_valid)
        add_item(cpu_presets::current_plan, L"Plan actual");
    for (unsigned i = 0; i < 9; ++i)
        if (i != selected && (i != 0 || defaults_valid))
            add_item(i, cpu_presets::names[i]);
    const auto slot = selected - 7;
    const auto picked = gdi_engine::popup_menu(copy_button, items.data(), count);
    if (!picked || !custom() || slot != selected - 7)
        return;
    const auto source = picked - 1;
    drafts[slot] = source == cpu_presets::current_plan ? current
                   : source == 0                       ? defaults
                   : source < 7                        ? cpu_presets::presets[source]
                   : drafts[source - 7]                ? *drafts[source - 7]
                                                       : config.custom[source - 7];
    populate();
    refresh_names();
}

void Panel::refresh_source() {
    SYSTEM_POWER_STATUS status{};
    int next = -1;
    if (GetSystemPowerStatus(&status) && status.ACLineStatus <= 1)
        next = status.ACLineStatus == 1 ? 0 : 1;
    if (next == power_source)
        return;
    power_source = next;
    SetWindowTextW(source_labels[0], next == 0 ? L"CA · en uso" : L"CA");
    SetWindowTextW(source_labels[1], next == 1 ? L"Batería · en uso" : L"Batería");
    InvalidateRect(panel, nullptr, TRUE);
}
} // namespace cpu_energy
