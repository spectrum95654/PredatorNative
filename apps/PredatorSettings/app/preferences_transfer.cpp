// Exportar, importar y restaurar preferencias.
#include "app.hpp"

namespace app {
void transfer_preferences(HWND h, bool importing) {
    if (!rgb_action_ready(h) || ui.hotkeys.worker_handle())
        return;
    wchar_t file[32768] = L"PredatorNative-settings.ini";
    if (importing)
        file[0] = 0;
    OPENFILENAMEW d{};
    d.lStructSize = sizeof(d);
    d.hwndOwner = h;
    d.lpstrFilter = L"Configuración INI\0*.ini\0Todos los archivos\0*.*\0\0";
    d.lpstrFile = file;
    d.nMaxFile = 32768;
    d.lpstrDefExt = L"ini";
    d.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (importing ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT);
    {
        ModalDialog modal;
        if (!(importing ? GetOpenFileNameW(&d) : GetSaveFileNameW(&d)))
            return;
    }
    try {
        if (importing) {
            preferences_store::import_settings(file);
            auto s = preferences_store::load();
            ui.dark = windows_theme::read_dark().value_or(false);
            dark_ui::set_theme(ui.dark);
            gdi_engine::set_container_background(h, dark_ui::bg);
            gdi_engine::set_window_theme(h, ui.dark);
            ui.header.set_dark(ui.dark);
            gdi_engine::apply_window_frame(h, ui.dark);
            ui.cooling.history.close_on_blur = s.cooling_close_on_blur;
            ui.saved = s.lighting;
            ui.rgb_unsaved = false;
            ui.failed_rgb = 0;
            populate(ui.saved);
            hotkeys_host::reload_preferences();
            if (ui.thermal && !thermal_panel::active())
                ui.thermal->reload();
            ui_status::show(h, L"Preferencias importadas; ajustes de hardware no aplicados");
        } else {
            if (ui.rgb_unsaved) {
                preferences_store::save_lighting(ui.saved);
                ui.rgb_unsaved = false;
            }
            preferences_store::export_settings(file);
            ui_status::show(h, L"Configuración exportada");
        }
    } catch (...) {
        ui_status::show(h, L"No se pudo transferir la configuración");
    }
}

void general_preferences(HWND h) {
    if (!rgb_action_ready(h) || ui.hotkeys.worker_handle())
        return;
    {
        ModalDialog modal;
        gdi_engine::DialogConfig dialog;
        dialog.title = L"Restaurar valores predeterminados";
        dialog.message =
            L"Restablece iluminación y teclas especiales. Conserva curvas térmicas, perfiles de Energía CPU y ajustes del firmware.";
        dialog.kind = gdi_engine::DialogKind::Confirmation;
        dialog.accept = L"Aceptar";
        dialog.cancel = L"Cancelar";
        if (gdi_engine::show_dialog(h, dialog) != gdi_engine::DialogResult::Accepted)
            return;
    }
    preferences_model::Settings next;
    start_rgb_batch(h, std::move(next.lighting), next.hotkeys);
}
} // namespace app
