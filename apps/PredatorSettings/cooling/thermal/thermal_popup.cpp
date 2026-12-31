#include "thermal_panel.hpp"
#include <GDIPopup.hpp>
#include <GDITheme.hpp>
#include <GDIDropdownModel.hpp>
#include <GDIActionModel.hpp>
#include <GDIVisualMetrics.hpp>

// Ajustes térmicos en un panel flotante que se abre bajo la tuerca.
namespace thermal_panel {
namespace {
constexpr int title_height = 30, gap = 8;
// Alturas estándar de GDIEngine: selector, botón y separación.
constexpr int field_height = gdi_engine::dropdown_anchor_height, button_height = gdi_engine::action_height,
              row_height = field_height + gdi_engine::standard_visual_metrics.gap;
constexpr const wchar_t *labels[]{L"Perfil", L"Intervalo de bajada", L"Retardo de subida",
                                  L"Histéresis térmica", L"Paso de velocidad",
                                  L"Rampa de subida",  L"Rampa de bajada"};

bool open(HWND popup, RECT area, unsigned, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    if (!SetParent(p.sheet, popup))
        return false;
    gdi_engine::set_container_background(p.sheet, dark_ui::theme.surface); // sigue el tema
    SetWindowPos(p.sheet, nullptr, area.left, area.top + p.px(title_height), area.right - area.left,
                 area.bottom - area.top - p.px(title_height), SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return true;
}

// Los controles vuelven a su dueño antes de que el panel flotante destruya sus hijos.
void close(HWND, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        if (IsWindowVisible(p.name))
            p.finish_name(true);
        if (!active() && !p.starting)
            p.collect();
    } catch (...) {}
    ShowWindow(p.sheet, SW_HIDE);
    SetParent(p.sheet, p.panel);
}

void title(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        gdi_engine::DrawContext c(dc, dpi, t);
        c.text({r.left, r.top, r.right, r.top + p.px(title_height - 6)}, L"Ajustes térmicos", p.heading,
               t.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } catch (...) {}
}
} // namespace

void Panel::create_sheet() {
    int column = 0;
    for (auto t : labels)
        column = (std::max)(column, text_width(t));
    column += gap;
    // Campos cortos: el texto más largo de fábrica más la flecha. Sigue la escala de la fuente.
    const int box = text_width(L"1. Silencioso") + 34;
    const int width = column + box, rows = 8;
    sheet_width = width;
    sheet_height = title_height + (rows - 1) * row_height + button_height;
    sheet = CreateWindowExW(WS_EX_CONTROLPARENT, L"PredatorNative.ThermalPanel", L"",
                            WS_CHILD | WS_CLIPCHILDREN, 0, 0, px(width), px(sheet_height - title_height), panel,
                            nullptr, GetModuleHandleW(nullptr), this);
    if (!sheet)
        throw std::runtime_error("Thermal settings");
    gdi_engine::set_container_background(sheet, dark_ui::theme.surface);
    to_sheet = true;
    int row = 0;
    auto label = [&] { add(L"STATIC", labels[row], 0, 0, row * row_height, column - gap, field_height); };
    auto combo = [&](int id, int list_height) {
        label();
        auto c = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, column, row * row_height, box,
                     list_height, id);
        // La parte cerrada del ComboBox añade unos 6 px de borde a la altura del elemento.
        SendMessageW(c, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), px(field_height - 6));
        ++row;
        return c;
    };
    label();
    slot = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, column, 0, box, 180, slot_id);
    SendMessageW(slot, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), px(field_height - 6));
    name = add(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, column, 0, box, field_height, name_id);
    SendMessageW(name, EM_SETLIMITTEXT, 32, 0);
    ShowWindow(name, SW_HIDE);
    SetWindowSubclass(slot, slot_proc, 1, reinterpret_cast<DWORD_PTR>(this));
    SetWindowSubclass(name, rename_proc, 1, reinterpret_cast<DWORD_PTR>(this));
    ++row;
    minutes = combo(interval_id, 240);
    for (auto v : thermal_model::intervals)
        append(minutes, v < 60 ? std::to_wstring(v) + L" s" : std::to_wstring(v / 60) + L" min");
    rise = combo(rise_id, 220);
    for (auto v : thermal_model::rise_delays)
        append(rise, std::to_wstring(v) + L" s");
    hysteresis = combo(hyst_id, 240);
    for (unsigned v = 1; v <= thermal_model::max_hysteresis; ++v)
        append(hysteresis, std::to_wstring(v) + L" °C");
    quant = combo(quant_id, 150);
    for (auto v : thermal_model::quantizers)
        append(quant, std::to_wstring(v) + L" %");
    ramp_up = combo(ramp_up_id, 240);
    ramp_down = combo(ramp_down_id, 240);
    for (unsigned v = 0; v <= thermal_model::max_ramp; ++v)
        for (auto box_window : {ramp_up, ramp_down})
            append(box_window, std::to_wstring(v) + L" %/s");
    save = add(L"BUTTON", L"Guardar", WS_TABSTOP, 0, row * row_height, width, button_height, save_id);
    gdi_engine::set_action_presentation(save, dark_ui::action_presentation<dark_ui::PG::ActionSave>());
    to_sheet = false;
}

void Panel::open_settings() {

    const auto inset = MulDiv(gdi_engine::popup_content_inset(static_cast<unsigned>(dpi)), 96, dpi);
    gdi_engine::PopupPanelConfig config;
    config.title = L"Ajustes térmicos";
    config.width = sheet_width + 2 * inset;
    config.height = sheet_height + 2 * inset;
    config.context = this;
    config.initialize = open;
    config.destroy = close;
    config.paint = title;
    expanded = true;
    InvalidateRect(gear, nullptr, FALSE);
    // Síncrono: vuelve cuando el panel se cierra.
    gdi_engine::show_popup_panel(gear, config);
    expanded = false;
    InvalidateRect(gear, nullptr, FALSE);
}
} // namespace thermal_panel
