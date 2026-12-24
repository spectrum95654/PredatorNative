// Iluminación: colores, valores numéricos y vista previa.
#include "app.hpp"
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/cards.hpp>
#endif

namespace app {
int color_index(HWND edit) {
    if (!edit)
        return -1;
    for (int i = 0; i < 4; ++i)
        if (ui.zone_color[i] == edit)
            return i;
    for (int i = 0; i < 2; ++i)
        if (ui.aux[i].color == edit)
            return i + 4;
    return -1;
}

int color_page(int index) {
    return index < 4 ? 0 : index - 3;
}

void commit_color(HWND h, HWND edit, bool finish) {
    int index = color_index(edit);
    if (index < 0 || !ui.ready || ui.updating || ui.close_pending || !IsWindowEnabled(edit))
        return;
    auto picker = index < 4 ? ui.zone_picker[index] : ui.aux[index - 4].picker;
    if (picker)
        InvalidateRect(picker, nullptr, TRUE);
    auto parsed = rgb::parse_hex_color(text(edit));
    if (!parsed) {
        if (finish) {
            UiUpdate update;
            set_color(edit, ui.committed_colors[index]);
            if (picker)
                InvalidateRect(picker, nullptr, TRUE);
        }
        return;
    }
    const auto next = *parsed;
    auto &previous = ui.committed_colors[index];
    if (!rgb::same_color(previous, next)) {
        previous = next;
        queue_rgb(h, color_page(index));
        if (ui.rgb_preview)
            InvalidateRect(ui.rgb_preview, nullptr, FALSE);
    }
    // On focus loss normalize only a complete value; no new hardware request.
    if (finish) {
        UiUpdate update;
        set_color(edit, next);
    }
}

int slider_page(HWND slider) {
    if (!slider)
        return -1;
    if (slider == ui.keyboard.speed || slider == ui.keyboard.brightness)
        return 0;
    for (int i = 0; i < 2; ++i)
        if (slider == ui.aux[i].speed || slider == ui.aux[i].brightness)
            return i + 1;
    return -1;
}

// Numeric fields commit on Enter or focus loss, never while digits are incomplete.
// Programmatic slider updates do not queue writes through EN_CHANGE.
int numeric_page(HWND edit) {
    if (!edit)
        return -1;
    for (int page = 0; page < 3; ++page) {
        auto &r = page == 0 ? ui.keyboard : ui.aux[page - 1];
        if (edit == r.speed_value || edit == r.brightness_value)
            return page;
    }
    return -1;
}

void commit_number(HWND h, HWND edit) {
    int page = numeric_page(edit);
    if (page < 0 || !ui.ready || ui.updating || !IsWindowEnabled(edit) || ui.close_pending)
        return;
    auto &r = page == 0 ? ui.keyboard : ui.aux[page - 1];
    bool speed = edit == r.speed_value;
    auto slider = speed ? r.speed : r.brightness;
    auto old = static_cast<unsigned>(slider_pos(slider));
    auto next = rgb::parse_slider_value(text(edit), speed ? 1u : 0u,
                                        speed ? rgb::speed_max(target_for_page(page)) : 100u);
    if (!next || (!speed && page == 0 && !rgb::native_keyboard_brightness(*next))) {
        UiUpdate update;
        set_num(edit, old);
        return;
    }
    if (text(edit) != std::to_wstring(*next)) {
        UiUpdate update;
        set_num(edit, *next);
    }
    if (*next != old) {
        slider_set(slider, *next);
        if (speed)
            r.last_speed = static_cast<int>(*next);
        else
            r.last_brightness = static_cast<int>(*next);
        queue_rgb(h, page, !speed);
        if (ui.rgb_preview)
            InvalidateRect(ui.rgb_preview, nullptr, FALSE);
    }
}

// Local color preview; only an accepted value enters the existing RGB queue.

void invalidate_swatch(HWND edit) {
    const int i = color_index(edit);
    if (i < 0)
        return;
    auto swatch = i < 4 ? ui.zone_picker[i] : ui.aux[i - 4].picker;
    if (swatch)
        InvalidateRect(swatch, nullptr, FALSE);
}

void close_picker(HWND h, bool accept, bool resize) {
    (void)h;
    (void)accept;
    (void)resize;
    auto edit = ui.picker_edit;
    ui.picker.close();
    ui.picker_edit = nullptr;
    invalidate_swatch(edit);
}

void choose_color(HWND parent, HWND edit) {
    const int index = color_index(edit);
    if (index < 0 || !ui.ready || ui.updating || ui.close_pending || !IsWindowEnabled(edit))
        return;
    if (index < 4 && ui.rgb_zone != index) {
        auto prev = ui.rgb_zone;
        ui.rgb_zone = index;
        InvalidateRect(ui.zone_picker[prev], nullptr, FALSE);
        InvalidateRect(ui.zone_picker[index], nullptr, FALSE);
        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
    }
    const auto c = ui.committed_colors[index];
    if (ui.picker.hwnd()) {
        if (ui.picker_edit == edit)
            return;
        auto old = ui.picker_edit;
        if (ui.picker.update_color({c.r, c.g, c.b})) {
            ui.picker_edit = edit;
            invalidate_swatch(old);
            invalidate_swatch(edit);
            return;
        }
        close_picker(parent);
    }
    ui.picker_edit = edit;
    if (!ui.picker.open(
            parent, {c.r, c.g, c.b},
            [](void *ctx, gdi_engine::color_model::LedColor c) {
                auto h = static_cast<HWND>(ctx);
                auto edit = ui.picker_edit;
                try {
                    if (IsWindow(edit) && !ui.close_pending) {
                        set_color(edit, {c.r, c.g, c.b});
                        commit_color(h, edit, true);
                    }
                } catch (...) {
                    ui_status::show(h, L"No se pudo aplicar el color");
                }
                ui.picker_edit = nullptr;
                invalidate_swatch(edit);
            },
            parent, gdi_engine::ColorPickerDock::Left, false)) {
        ui.picker_edit = nullptr;
        ui_status::show(parent, L"No se pudo abrir el selector");
        return;
    }
    invalidate_swatch(edit);
}

void make_row(HWND h, Row &r, int id, bool keyboard) {
    r.effect =
        control(h, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 16, 157, 244, 250, id);
    for (size_t j = 0; j < (keyboard ? 9u : 4u); ++j)
        add(r.effect, effect_names[j]);
    r.speed = control(h, TRACKBAR_CLASSW, L"", TBS_NOTICKS | WS_TABSTOP, 16, 211, 194, 33, 400 + id);
    slider_range(r.speed, 1, rgb::speed_max(keyboard ? LedTarget::Keyboard : LedTarget::Button));
    r.speed_value = control(h, L"EDIT", L"", ES_NUMBER | ES_CENTER | ES_AUTOHSCROLL | WS_TABSTOP, 214, 211,
                            46, 24, 0, WS_EX_CLIENTEDGE);
    SendMessageW(r.speed_value, EM_SETLIMITTEXT, 3, 0);
    r.brightness = control(h, TRACKBAR_CLASSW, L"", (keyboard ? TBS_AUTOTICKS : TBS_NOTICKS) | WS_TABSTOP, 16,
                           266, 194, 28, 500 + id);
    slider_range(r.brightness, 0, keyboard ? 4 : 100);
    SendMessageW(r.brightness, TBM_SETPAGESIZE, 0, keyboard ? 1 : 10);
    r.brightness_value = control(h, L"EDIT", L"", ES_NUMBER | ES_CENTER | ES_AUTOHSCROLL | WS_TABSTOP, 214,
                                 266, 46, 24, 0, WS_EX_CLIENTEDGE);
    SendMessageW(r.brightness_value, EM_SETLIMITTEXT, 3, 0);
    if (keyboard) {
        r.direction = control(h, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 16, 317, 244, 110);
        add(r.direction, L"Izquierda");
        add(r.direction, L"Derecha");
    } else {
        r.color = control(h, L"EDIT", L"", ES_UPPERCASE | WS_TABSTOP | ES_CENTER, 16, 337, 118, 25, 0,
                          WS_EX_CLIENTEDGE);
        r.picker = control(h, L"BUTTON", L"Elegir color", BS_OWNERDRAW | WS_TABSTOP, 16, 303, 118, 32,
                           PICK_AUX + id - 201);
        SendMessageW(r.color, EM_SETLIMITTEXT, 6, 0);
    }
}

void draw_rgb_preview(const DRAWITEMSTRUCT &d) {
    const int b = ui.saved.muted ? 0 : slider_pos(current_row().brightness);
    const auto shade = [b](COLORREF c) {
        return b ? RGB(GetRValue(c) * b / 100, GetGValue(c) * b / 100, GetBValue(c) * b / 100) : RGB(8, 8, 8);
    };
    const auto color = [&](int i) {
        const auto c = ui.committed_colors[i];
        return shade(RGB(c.r, c.g, c.b));
    };
    constexpr COLORREF samples[] = {RGB(185, 40, 91), RGB(105, 81, 203), RGB(35, 140, 174),
                                    RGB(57, 183, 109)};
    if (ui.page == 0) {
        auto count = rgb::color_count(LedTarget::Keyboard, ui.keyboard.mode);
        std::array<COLORREF, 4> colors{};
        for (int i = 0; i < 4; ++i)
            colors[i] = count ? color(count == 4 ? i : 0) : shade(samples[i]);
#ifdef PREDATOR_NEXUS_SHARED
        nexus::ui::keyboard_preview(d,colors,count ? ui.rgb_zone : -1);
#else
        gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
            gdi_engine::draw_rgb_preview(item.hDC, item.rcItem, colors, count ? ui.rgb_zone : -1);
        });
#endif
    } else {
        const auto rgb_color = rgb::color_count(target_for_page(ui.page), current_row().mode)
                                   ? color(ui.page + 3)
                                   : shade(samples[2]);
        gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
            gdi_engine::draw_rgb_aux_preview(item.hDC, item.rcItem, ui.dpi, ui.page, rgb_color);
        });
    }
}

void draw_color(const DRAWITEMSTRUCT &d, HWND edit) {
    int index = color_index(edit);
    if (index < 0)
        return;
    const auto c = ui.committed_colors[index];
    bool selected = index < 4 && ui.page == 0 ? ui.rgb_zone == index : true;
    auto label = index < 4 ? L"Zona " + std::to_wstring(index + 1) : std::wstring(L"Color");
    gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
        gdi_engine::draw_color_swatch(item, RGB(c.r, c.g, c.b), selected, label.c_str());
    });
}
} // namespace app
