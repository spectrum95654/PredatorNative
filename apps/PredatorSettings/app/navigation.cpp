// Cambio de página, iconos de módulo y tema.
#include "app.hpp"
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/module_tile.hpp>
#endif

namespace app {
void draw_module(const DRAWITEMSTRUCT &d) {
    int i = static_cast<int>(d.CtlID) - MODULE;
    bool active = i == (ui.cpu_page        ? 4
                        : ui.hotkeys_page  ? 3
                        : ui.hardware_page ? 2
                        : ui.controls_page ? 5
                        : ui.cooling_page  ? 1
                                           : 0);
#ifdef PREDATOR_NEXUS_SHARED
    nexus::ui::draw_module_tile(d,i==5 ? 6 : i,active);
#else
    gdi_engine::paint_owner_item(
        d, [&](const DRAWITEMSTRUCT &item) { gdi_engine::draw_module_tile(item, i == 5 ? 6 : i, active); });
#endif
}

void show_page(HWND h, int module, int page, bool initial) {
    if (!initial && ((module == 0 && rgb_visible() && ui.page == page) || (module == 1 && ui.cooling_page) ||
                     (module == 2 && ui.hardware_page) || (module == 3 && ui.hotkeys_page) ||
                     (module == 4 && ui.cpu_page) || (module == 5 && ui.controls_page)))
        return;
    close_picker(h, false, false);
    ui_status::context(h, L"");
    ui_status::show(h, L"");
    const int previous_module = ui.controls_page   ? 5
                                : ui.cpu_page      ? 4
                                : ui.hotkeys_page  ? 3
                                : ui.hardware_page ? 2
                                : ui.cooling_page  ? 1
                                                   : 0;
    if (module == 5 && !ui.controls.panel)
        ui.controls.create(h, ui.font, ui.value_font, ui.dpi, settings::layout::panel_top);
    if (module == 4 && !ui.cpu_energy_panel.panel)
        ui.cpu_energy_panel.create(h, ui.font, ui.dpi, settings::layout::panel_top);
    if (module == 1 && !ui.cooling.panel)
        ui.cooling.create(h, ui.font, ui.value_font, ui.help, ui.dpi, settings::layout::panel_top);
    if (module == 3 && !ui.profiles_created) {
        ui.hotkeys.create(h, ui.font, ui.heading, ui.value_font, ui.battery_font, ui.dpi,
                          settings::layout::panel_top);
        ui.profiles_created = true;
    }
    if (module == 2 && !settings_panel::window()) {
        auto panel = settings_panel::create(h, ui.font, ui.heading, ui.help, ui.dpi);
        control(panel, L"STATIC", L"Temporizador del teclado", SS_CENTERIMAGE, 16, settings::layout::timer_y,
                234, 24);
        ui.timer = control(panel, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 266,
                           settings::layout::timer_y + 2, 40, 20, TIMER_SWITCH);
        visible(ui.timer, false);
        EnableWindow(ui.timer, FALSE);
    }
    commit_number(h, GetFocus());
    commit_color(h, GetFocus(), true);
    queue_cooling(h, ui.cooling.request_speed(GetFocus(), true, true));
    const bool entering_cooling = module == 1 && !ui.cooling_page;
    const bool entering_keyboard = module == 0 && page == 0 && (initial || !rgb_visible() || ui.page != 0);
    if (entering_keyboard) {
        ui.ec_brightness.reset();
        ui.brightness_pending = true;
    } else if (module != 0 || page != 0)
        ui.brightness_pending = false;
    if (module != 2 && ui.hardware_page) {
        scroll_system(h, 0);
        ui.system_scroll = 0;
    }
    if (module != 1) {
        if (ui.cooling_page)
            ui.cooling.history.gap(GetTickCount64());
        stop_cooling(h);
        ui.thermal_exit.reset();
    }
    {
        UiUpdate update;
        ui.hardware_page = module == 2;
        ui.cooling_page = module == 1;
        ui.hotkeys_page = module == 3;
        ui.thermal_page = module == 1 && (ui.thermal_page || thermal_panel::active() ||
                                          (ui.thermal && ui.thermal->starting));
        if (ui.thermal_page)
            ensure_thermal(h);
        ui.controls_page = module == 5;
        ui.controls.show(ui.controls_page);
        ui.cpu_page = module == 4;
        ui.cpu_energy_panel.show(ui.cpu_page);
        if (ui.thermal)
            ui.thermal->show(ui.thermal_page);
        if (ui.profiles_created)
            ui.hotkeys.show(ui.hotkeys_page);
        settings_panel::show(ui.hardware_page && !IsIconic(h));
        if (ui.cooling_page)
            ui.cooling.set_thermal(ui.thermal_page);
        ui.cooling.show(ui.cooling_page);
        for (auto child : ui.rgb_controls)
            visible(child, module == 0);
        if (module == 0) {
            if (ui.page != page)
                ui.rgb_zone = 0;
            ui.page = page;
            page_display();
        }
        for (auto c : ui.modules)
            InvalidateRect(c, nullptr, FALSE);
    }
    KillTimer(h, BRIGHTNESS_TICK);
    if (module == 0 && page == 0)
        SetTimer(h, BRIGHTNESS_TICK, 1000, nullptr);
    sync_battery_events(h);
    timer_display();
    sync_settings();
    if (entering_cooling && !ui.thermal_page) {
        ui.cooling_initial = true;
        ui.cooling.observe({});
        ui.cooling.clear_rpms();
        cooling_enable(true);
        arm_cooling(h, 1);
    } else if (!ui.cooling_page)
        stop_cooling(h);
    if (module != previous_module)
        if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr)) {
            DWORD_PTR ack = 0;
            SendMessageTimeoutW(host, predator_ipc::page_set_message, static_cast<WPARAM>(module), 0,
                                SMTO_ABORTIFHUNG | SMTO_BLOCK, 150, &ack);
        }
    if (module != 0)
        fit_window(h);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

// Aplica el tema a la aplicación; la preferencia es la de Windows.
void apply_theme(HWND h, bool dark) {
    if (ui.dark == dark)
        return;
    ui.dark = dark;
    dark_ui::set_theme(ui.dark);
    gdi_engine::set_container_background(h, dark_ui::bg);
    gdi_engine::set_window_theme(h, ui.dark);
    ui.header.set_dark(ui.dark);
    gdi_engine::apply_window_frame(h, ui.dark);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
} // namespace app
