// Iluminación: colores, valores numéricos y vista previa.
#include <algorithm>
#include <cmath>
#include "app/app.hpp"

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
        r.direction = control(h, L"COMBOBOX", L"",
                              CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_TABSTOP,
                              16, 317, 244, 110, 203);
        add(r.direction, L"");
        add(r.direction, L"");
        SendMessageW(r.direction, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), px(30));
        SendMessageW(r.direction, CB_SETITEMHEIGHT, 0, px(30));
    } else {
        r.color = control(h, L"EDIT", L"", ES_UPPERCASE | WS_TABSTOP | ES_CENTER, 16, 337, 118, 25, 0,
                          WS_EX_CLIENTEDGE);
        r.picker = control(h, L"BUTTON", L"Elegir color", BS_OWNERDRAW | WS_TABSTOP, 16, 303, 118, 32,
                           PICK_AUX + id - 201);
        SendMessageW(r.color, EM_SETLIMITTEXT, 6, 0);
    }
}

constexpr LedColor quick_colors[] = {{255, 45, 45}, {255, 159, 26}, {255, 225, 26}, {57, 208, 122},
                                     {35, 166, 224}, {59, 91, 255}, {138, 92, 255}, {255, 255, 255}};
constexpr int zone_keys[] = {4, 6, 4, 4}; // Keys per row in each keyboard zone.

// Screen-only colour: dim values are lifted so the hue stays visible.
static COLORREF preview_color(COLORREF c, double level) {
    int rgb_value[] = {GetRValue(c), GetGValue(c), GetBValue(c)};
    const int top = std::max({rgb_value[0], rgb_value[1], rgb_value[2]});
    for (int &v : rgb_value) {
        if (top && top < 180)
            v = v * 180 / top;
        v = static_cast<int>(v * level + 34 * (1 - level));
    }
    return RGB(rgb_value[0], rgb_value[1], rgb_value[2]);
}

// Approximation of each firmware effect for one key column (0..17).
static double effect_level(size_t mode, double t, int x) {
    const auto wrap = [](double v, double n) { return v - n * std::floor(v / n); };
    switch (mode) {
    case 2: return .25 + .75 * (.5 + .5 * std::sin(t));
    case 4: return .2 + .8 * (.5 + .5 * std::sin(t * 1.5 - x * .45));
    case 5: return wrap(x - t * 5, 10) < 5 ? 1 : .15;
    case 6: return std::abs(x - 8.5) < wrap(t * 4, 10) ? 1 : .15;
    case 7: return std::max(.1, 1 - wrap(t * 7 - x, 24) / 7);
    case 8: return std::sin(t * 3 + x * 2.4) > .8 ? 1 : .15;
    default: return 1;
    }
}

void draw_direction(const DRAWITEMSTRUCT &d) {
    if (d.itemID > 1)
        return;
    const auto theme = gdi_engine::theme_for_window(d.hwndItem);
    const bool edit_field = (d.itemState & ODS_COMBOBOXEDIT) != 0;
    const bool highlighted = !edit_field && (d.itemState & ODS_SELECTED) != 0;
    const bool disabled = (d.itemState & ODS_DISABLED) != 0;
    const RECT r = d.rcItem;
    const COLORREF face = highlighted ? theme.selected : theme.surface;
    if (edit_field)
        gdi_engine::paint_rounded_frame(d.hDC, r, px(6), theme.background, face, theme.border);
    else
        gdi_engine::fill(d.hDC, r, face);
    const auto glyph = d.itemID == 0 ? gdi_engine::Glyph::ChevronLeft : gdi_engine::Glyph::ChevronRight;
    const COLORREF ink = disabled ? theme.muted : highlighted ? theme.accent : theme.text;
    gdi_engine::draw(d.hDC, (r.left + r.right) / 2, (r.top + r.bottom) / 2, px(17), glyph, ink, face);
}

void draw_rgb_preview(const DRAWITEMSTRUCT &d) {
    const auto &row = current_row();
    const int b = ui.saved.muted ? 0 : slider_pos(row.brightness);
    const size_t mode = rgb::mode_index(row.mode);
    const bool animated = b && mode >= 2;
    const double t = animated ? GetTickCount64() / 1000.0 * std::max(1, slider_pos(row.speed)) * .6 : 0;
    const double light = b ? .35 + .65 * b / 100 : 0;
    constexpr COLORREF samples[] = {RGB(185, 40, 91), RGB(105, 81, 203), RGB(35, 140, 174), RGB(57, 183, 109)};
    const auto count = rgb::color_count(target_for_page(ui.page), row.mode);
    const auto base = [&](int zone) {
        if (!count)
            return samples[(zone + (mode == 3 ? static_cast<int>(t) : 0)) % 4];
        const auto c = ui.committed_colors[ui.page == 0 ? (count == 4 ? zone : 0) : ui.page + 3];
        return static_cast<COLORREF>(RGB(c.r, c.g, c.b));
    };
    gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
        if (ui.page != 0) {
            gdi_engine::draw_rgb_aux_preview(item.hDC, item.rcItem, ui.dpi, ui.page,
                                             preview_color(base(2), light * effect_level(mode, t, 0)));
            return;
        }
        const RECT r = item.rcItem;
        gdi_engine::fill(item.hDC, r, RGB(34, 34, 34));
        const int gap = px(3), width = r.right - r.left - px(16), height = (r.bottom - r.top - px(16)) / 5;
        int left = r.left + px(8), column = 0;
        for (int zone = 0; zone < 4; ++zone) {
            const int span = width * zone_keys[zone] / 18;
            for (int line = 0; line < 5; ++line)
                for (int key = 0; key < zone_keys[zone]; ++key) {
                    const RECT k{left + key * span / zone_keys[zone], r.top + px(8) + line * height,
                                 left + (key + 1) * span / zone_keys[zone] - gap,
                                 r.top + px(8) + (line + 1) * height - gap};
                    gdi_engine::fill(item.hDC, k,
                                     preview_color(base(zone), light * effect_level(mode, t, column + key)));
                }
            if (count && ui.rgb_zone == zone)
                gdi_engine::fill(item.hDC, {left, r.bottom - px(5), left + span - gap, r.bottom - px(2)},
                                 RGB(77, 163, 255));
            left += span;
            column += zone_keys[zone];
        }
    });
    // One-shot chain: it stops by itself as soon as the preview is no longer painted.
    if (animated)
        SetTimer(GetParent(d.hwndItem), 0x5247, 66, [](HWND h, UINT, UINT_PTR id, DWORD) {
            KillTimer(h, id);
            if (ui.rgb_preview && IsWindowVisible(ui.rgb_preview))
                InvalidateRect(ui.rgb_preview, nullptr, FALSE);
        });
}

void style_effect_button(int i, bool selected) {
    static constexpr gdi_engine::Glyph icons[] = {
        gdi_engine::Glyph::Edit,      gdi_engine::Glyph::Rectangle, gdi_engine::Glyph::Wind,
        gdi_engine::Glyph::Palette,   gdi_engine::Glyph::Activity,  gdi_engine::Glyph::NextTrack,
        gdi_engine::Glyph::Maximize,  gdi_engine::Glyph::LiftOff,   gdi_engine::Glyph::Rain};
    gdi_engine::ActionPresentation look;
    look.custom_glyph = icons[i];
    look.selected = selected;
    look.layout.icon_size = 16;
    look.layout.padding = 4;
    gdi_engine::set_action_presentation(ui.effect_button[i], look);
}

void make_rgb_extras(HWND h) {
    const auto keep = [](HWND c) {
        if (!c)
            throw std::runtime_error("RGB control");
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui.font), TRUE);
        ui.rgb_controls.push_back(c);
        return c;
    };
    for (int i = 0; i < 9; ++i) {
        gdi_engine::ActionPresentation look;
        ui.effect_button[i] = keep(gdi_engine::create_action_button(h, RGB_EFFECT + i, effect_names[i], look));
        style_effect_button(i, false);
    }
    for (int i = 0; i < 8; ++i)
        ui.quick_color[i] =
            control(h, L"BUTTON", L"Color rápido", BS_OWNERDRAW | WS_TABSTOP, 16 + i * 36, 0, 30, 28, RGB_QUICK + i);
    gdi_engine::ActionPresentation look;
    look.custom_glyph = gdi_engine::Glyph::Fill;
    look.layout.icon_size = 16;
    look.layout.padding = 4;
    ui.same_color = keep(gdi_engine::create_action_button(h, RGB_SAME, L"Mismo color en todas", look));
}

void draw_quick_color(const DRAWITEMSTRUCT &d, int index) {
    const auto c = quick_colors[index];
    gdi_engine::paint_owner_item(d, [&](const DRAWITEMSTRUCT &item) {
        gdi_engine::draw_color_swatch(item, RGB(c.r, c.g, c.b), false, L"");
    });
}

static void set_zone_color(HWND h, HWND edit, LedColor c) {
    if (!edit || !IsWindowEnabled(edit))
        return;
    set_color(edit, c);
    commit_color(h, edit, true);
}

void apply_quick_color(HWND h, int index) {
    close_picker(h);
    set_zone_color(h, ui.page == 0 ? ui.zone_color[ui.rgb_zone] : current_row().color, quick_colors[index]);
}

void same_color_everywhere(HWND h) {
    close_picker(h);
    const auto c = ui.committed_colors[ui.rgb_zone];
    for (auto edit : ui.zone_color)
        set_zone_color(h, edit, c);
}

void pick_preview_zone() {
    if (ui.page != 0 || !rgb::color_count(LedTarget::Keyboard, ui.keyboard.mode))
        return;
    const DWORD pos = GetMessagePos();
    POINT p{static_cast<short>(LOWORD(pos)), static_cast<short>(HIWORD(pos))};
    ScreenToClient(ui.rgb_preview, &p);
    RECT r{};
    GetClientRect(ui.rgb_preview, &r);
    const int column = r.right ? p.x * 18 / r.right : 0;
    ui.rgb_zone = column < 4 ? 0 : column < 10 ? 1 : column < 14 ? 2 : 3;
    for (auto picker : ui.zone_picker)
        InvalidateRect(picker, nullptr, FALSE);
    InvalidateRect(ui.rgb_preview, nullptr, FALSE);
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
