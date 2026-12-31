#include "modes_editor.hpp"
#include "modes_options.hpp"
#include "controls/panel/controls_panel.hpp"
#include "predator/power/profiles.hpp"
#include <GDIPopup.hpp>
#include <GDIAction.hpp>
#include <algorithm>

namespace modes_editor {
namespace {
using modes_model::count;
using modes_model::fields;
constexpr int combo_id = 2000, copy_id = 2100, save_id = 2101;
constexpr int left = 108, column = 176, step = 182, top = 58, row = 36, wide = 648;

struct Editor {
    HFONT font{};
    RECT area{};
    unsigned dpi = 96;
    modes_model::Modes values{};
    HWND combo[count][fields]{};
    std::vector<unsigned> hz[count]; // valor guardado de cada opción de frecuencia
    std::vector<unsigned> rates;

    int px(int n) const {
        return gdi_engine::scale(n, dpi);
    }
};

void select_value(Editor &e, unsigned m, unsigned f, unsigned value) {
    int index = static_cast<int>(value);
    if (f == modes_model::Hz) {
        const auto at = std::find(e.hz[m].begin(), e.hz[m].end(), value);
        index = at == e.hz[m].end() ? 0 : static_cast<int>(at - e.hz[m].begin());
    }
    SendMessageW(e.combo[m][f], CB_SETCURSEL, index, 0);
    InvalidateRect(e.combo[m][f], nullptr, FALSE);
}

void add_option(HWND combo, const modes::Option &o) {
    const auto i = static_cast<int>(SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(o.text)));
    if (o.icon)
        gdi_engine::set_dropdown_item_icon(combo, i, o.icon);
    gdi_engine::set_dropdown_item_tone(combo, i, o.tone);
}

void fill_hz(Editor &e, unsigned m) {
    const HWND combo = e.combo[m][modes_model::Hz];
    constexpr auto screen = modes::glyph_icon<gdi_engine::Glyph::System>;
    add_option(combo, modes::keep);
    add_option(combo, {L"Máxima", screen, modes::NoticeKind::Warning});
    e.hz[m] = {0, modes_model::hz_max};
    auto list = e.rates;
    const unsigned saved = e.values[m][modes_model::Hz];
    if (saved > modes_model::hz_max && std::find(list.begin(), list.end(), saved) == list.end())
        list.push_back(saved);
    for (const unsigned hz : list) {
        const auto text = std::to_wstring(hz) + L" Hz";
        add_option(combo, {text.c_str(), screen,
                           hz <= 60 ? modes::NoticeKind::Success : modes::NoticeKind::Info});
        e.hz[m].push_back(hz);
    }
}

// "Usar lo actual": copia a la columna lo que se pueda leer; lo demás queda igual.
void copy_current(Editor &e, unsigned m) {
    const auto state = controls_panel::read_module_state();
    auto &v = e.values[m];
    try {
        v[modes_model::Profile] = 5 - static_cast<unsigned>(predator::profile_status().current);
    } catch (...) {}
    if (state.thermal)
        v[modes_model::Cooling] = 4;
    else if (state.cooling)
        v[modes_model::Cooling] = static_cast<unsigned>(*state.cooling) + 1;
    if (state.energy && *state.energy < cpu_presets::current_plan)
        v[modes_model::Cpu] = *state.energy + 1;
    if (state.lights_off)
        v[modes_model::Lights] = *state.lights_off ? 2 : 1;
    const auto display = controls_panel::Panel::read_display();
    if (std::find(e.hz[m].begin(), e.hz[m].end(), display.current) != e.hz[m].end())
        v[modes_model::Hz] = display.current;
    for (unsigned f = 0; f < fields; ++f)
        select_value(e, m, f, v[f]);
}

HWND action(Editor &e, HWND h, int id, const wchar_t *text, gdi_engine::Glyph glyph, int x, int y) {
    gdi_engine::ActionPresentation look;
    look.custom_glyph = glyph;
    look.layout.icon_size = 16;
    look.layout.padding = 4;
    look.selected = id == save_id;
    const HWND b = gdi_engine::create_action_button(h, id, text, look);
    if (!b)
        throw std::runtime_error("Modes button");
    gdi_engine::place(b, e.area.left + e.px(x), e.area.top + e.px(y), e.px(column), e.px(30));
    SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(e.font), TRUE);
    return b;
}

bool init(HWND h, RECT area, unsigned dpi, void *context) noexcept {
    auto &e = *static_cast<Editor *>(context);
    try {
        e.area = area;
        e.dpi = dpi;
        e.rates = controls_panel::Panel::read_display().rates;
        for (unsigned m = 0; m < count; ++m) {
            const int x = left + static_cast<int>(m) * step;
            for (unsigned f = 0; f < fields; ++f) {
                const HWND c = gdi_engine::create_rounded_dropdown(
                    h, combo_id + static_cast<int>(m * fields + f), gdi_engine::theme_for_window(h));
                if (!c)
                    return false;
                e.combo[m][f] = c;
                SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(e.font), TRUE);
                if (f == modes_model::Hz)
                    fill_hz(e, m);
                else
                    for (const auto &o : modes::options(f))
                        add_option(c, o);
                gdi_engine::place(c, area.left + e.px(x), area.top + e.px(top + static_cast<int>(f) * row),
                                  e.px(column), e.px(30));
                select_value(e, m, f, e.values[m][f]);
            }
            action(e, h, copy_id + 10 + static_cast<int>(m), L"Usar lo actual", gdi_engine::Glyph::Refresh, x,
                   top + static_cast<int>(fields) * row + 4);
        }
        action(e, h, save_id, L"Guardar", gdi_engine::Glyph::Success, left + 2 * step,
               top + static_cast<int>(fields) * row + 42);
        return true;
    } catch (...) {
        return false;
    }
}

void paint(HDC dc, RECT r, unsigned, const gdi_engine::Theme &t, void *context) noexcept {
    auto &e = *static_cast<Editor *>(context);
    gdi_engine::DrawContext c(dc, e.dpi, t);
    auto text = [&](int x, int y, int w, const wchar_t *value, UINT align) {
        c.text({r.left + e.px(x), r.top + e.px(y), r.left + e.px(x + w), r.top + e.px(y + 28)}, value, e.font,
               t.text, align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };
    text(0, 0, wide, L"Ajustar modos", DT_CENTER);
    for (unsigned m = 0; m < count; ++m)
        text(left + static_cast<int>(m) * step, 28, column, modes_model::names[m], DT_CENTER);
    constexpr const wchar_t *labels[] = {L"Perfil", L"Refrigeración", L"Energía CPU", L"Iluminación",
                                         L"Frecuencia"};
    for (unsigned f = 0; f < fields; ++f)
        text(8, top + static_cast<int>(f) * row + 1, left - 8, labels[f], DT_LEFT);
}

bool message(HWND h, UINT m, WPARAM w, LPARAM, LRESULT &out, void *context) noexcept {
    if (m != WM_COMMAND)
        return false;
    auto &e = *static_cast<Editor *>(context);
    const int id = LOWORD(w), code = HIWORD(w);
    try {
        if (code == CBN_SELCHANGE && id >= combo_id && id < combo_id + static_cast<int>(count * fields)) {
            const unsigned mode = (id - combo_id) / fields, f = (id - combo_id) % fields;
            const auto i = static_cast<int>(SendMessageW(e.combo[mode][f], CB_GETCURSEL, 0, 0));
            if (i >= 0)
                e.values[mode][f] = f == modes_model::Hz ? e.hz[mode].at(i) : static_cast<unsigned>(i);
        } else if (code == BN_CLICKED && id >= copy_id + 10 && id < copy_id + 10 + static_cast<int>(count)) {
            copy_current(e, id - copy_id - 10);
        } else if (code == BN_CLICKED && id == save_id) {
            preferences_store::save_modes(e.values);
            PostMessageW(h, WM_CLOSE, 0, 0);
        } else
            return false;
    } catch (...) {
        ui_status::show(h, L"No se pudo guardar o leer el modo");
    }
    out = 0;
    return true;
}
} // namespace

void show(HWND anchor, HFONT font) {
    Editor e;
    e.font = font;
    e.values = preferences_store::load().modes;
    gdi_engine::PopupPanelConfig config;
    config.title = L"Ajustar modos";
    config.width = wide + 16;
    config.height = top + static_cast<int>(fields) * row + 92;
    config.context = &e;
    config.initialize = init;
    config.paint = paint;
    config.message = message;
    gdi_engine::show_popup_panel(anchor, config);
}
} // namespace modes_editor
