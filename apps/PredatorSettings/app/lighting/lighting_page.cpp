// Iluminación: contenido de la página.
#include "app/app.hpp"

namespace app {
Row &current_row() {
    return ui.page == 0 ? ui.keyboard : ui.aux[ui.page - 1];
}

LedTarget target_for_page(int page) {
    return rgb::target_at(static_cast<size_t>(page));
}

Row &row_for_page(int page) {
    return page == 0 ? ui.keyboard : ui.aux[page - 1];
}

LedTarget row_target(const Row &r) {
    return &r == &ui.keyboard ? LedTarget::Keyboard : &r == &ui.aux[0] ? LedTarget::Button : LedTarget::Lid;
}

void row_values(Row &r) {
    UiUpdate update;
    r.last_brightness = slider_pos(r.brightness);
    r.last_speed = slider_pos(r.speed);
    set_num(r.brightness_value, static_cast<unsigned>(r.last_brightness));
    if (rgb::has_speed(r.mode))
        set_num(r.speed_value, static_cast<unsigned>(r.last_speed));
    else
        SetWindowTextW(r.speed_value, L"—");
}

void sync_row(Row &r) {
    UiUpdate update;
    const bool dyn = rgb::has_speed(r.mode), colored = rgb::color_count(row_target(r), r.mode) != 0;
    EnableWindow(r.speed, dyn);
    EnableWindow(r.speed_value, dyn);
    if (r.direction)
        EnableWindow(r.direction, rgb::has_direction(r.mode));
    if (r.color)
        EnableWindow(r.color, colored);
    if (r.picker)
        EnableWindow(r.picker, colored);
    row_values(r);
}

void sync_keyboard() {
    UiUpdate update;
    auto &r = ui.keyboard;
    sync_row(r);
    const auto n = rgb::color_count(LedTarget::Keyboard, r.mode);
    for (size_t i = 0; i < 4; ++i) {
        EnableWindow(ui.zone_color[i], i < n);
        EnableWindow(ui.zone_picker[i], i < n);
    }
}

void sync_rgb_actions() {
    UiUpdate update;
    const bool batch = ui.work == Ui::Work::RGBBatch;
    const bool editable = !ui.saved.muted && !batch;
    for (int i = 0; i < 3; ++i) {
        auto &r = row_for_page(i);
        EnableWindow(r.effect, editable);
        EnableWindow(r.brightness, editable);
        EnableWindow(r.brightness_value, editable);
        if (i == 0)
            sync_keyboard();
        else
            sync_row(r);
        if (!editable)
            for (auto c : {r.speed, r.speed_value, r.direction, r.color, r.picker})
                if (c)
                    EnableWindow(c, FALSE);
    }
    if (!editable)
        for (size_t i = 0; i < 4; ++i) {
            EnableWindow(ui.zone_color[i], FALSE);
            EnableWindow(ui.zone_picker[i], FALSE);
        }
    const bool colors = editable && rgb::color_count(target_for_page(ui.page), current_row().mode) != 0;
    for (auto c : ui.effect_button)
        gdi_engine::set_native_enabled(c, editable);
    const bool steer = editable && rgb::has_direction(ui.keyboard.mode);
    for (int i = 0; i < 2; ++i) {
        gdi_engine::ActionPresentation arrow;
        arrow.custom_glyph = i ? gdi_engine::Glyph::ChevronRight : gdi_engine::Glyph::ChevronLeft;
        arrow.show_text = false;
        arrow.selected = steer && selected(ui.keyboard.direction) == i;
        arrow.layout.icon_size = 16;
        arrow.layout.padding = 4;
        gdi_engine::set_action_presentation(ui.direction_button[i], arrow);
        gdi_engine::set_native_enabled(ui.direction_button[i], steer);
    }
    for (auto c : ui.quick_color)
        EnableWindow(c, colors);
    gdi_engine::set_native_enabled(ui.same_color, colors);
    if (ui.rgb_power) {
        EnableWindow(ui.rgb_power, !batch);
        InvalidateRect(ui.rgb_power, nullptr, FALSE);
    }
    if (ui.rgb_preview && IsWindowVisible(ui.rgb_preview))
        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
}

void page_display() {
    auto show_row = [](Row &r, bool show) {
        for (auto h : {r.brightness, r.brightness_value})
            visible(h, show);
        visible(r.effect, false); // Kept as the selection holder for the effect buttons.
        visible(r.speed, show && rgb::has_speed(r.mode));
        visible(r.speed_value, show && rgb::has_speed(r.mode));
        visible(r.direction, false); // Guarda la selección de las flechas.
        const bool colored = rgb::color_count(row_target(r), r.mode) != 0;
        visible(r.color, show && colored);
        visible(r.picker, show && colored);
    };
    show_row(ui.keyboard, ui.page == 0);
    for (int i = 0; i < 2; ++i)
        show_row(ui.aux[i], ui.page == i + 1);
    auto &r = current_row();
    const auto n = rgb::color_count(target_for_page(ui.page), r.mode);
    const bool wave = rgb::has_direction(r.mode);
    visible(ui.direction_label, wave);
    visible(ui.speed_label, rgb::has_speed(r.mode));
    visible(ui.rgb_preview, true);
    visible(ui.rgb_divider, true);
    const auto l = settings::layout::rgb_layout(n != 0);
    auto move = [&](HWND c, int x, int y, int w, int ht) {
        if (c)
            SetWindowPos(c, nullptr, px(x), px(y), px(w),
                         gdi_engine::is_rounded_dropdown(c) ? px(30) : px(ht), SWP_NOZORDER | SWP_NOACTIVATE);
    };
    // Brillo, velocidad y dirección se reparten la fila según cuántos haya.
    const bool speed = rgb::has_speed(r.mode);
    const int columns = 1 + (speed ? 1 : 0) + (wave ? 1 : 0);
    constexpr int gap = 8, control_height = 30, value_height = 25;
    const int width = (settings::layout::content - (columns - 1) * gap) / columns;
    move(ui.effect_label, 16, l.effect_label, settings::layout::content, 18);
    const int effects_shown = ui.page == 0 ? 9 : 4;
    for (int i = 0; i < 9; ++i) {
        if (ui.page == 0)
            move(ui.effect_button[i], 16 + (i % 5) * 118, l.effect + (i / 5) * 34, 114, 30);
        else
            move(ui.effect_button[i], 16 + i * 148, l.effect, 142, 30);
        visible(ui.effect_button[i], i < effects_shown);
        style_effect_button(i, effects[i] == r.mode);
    }
    move(ui.brightness_label, 16, l.brightness_label, width, 18);
    move(r.brightness, 16, l.brightness, width - 58, control_height);
    move(r.brightness_value, 16 + width - 48, l.brightness + (control_height - value_height) / 2, 48,
         value_height);
    const int speed_x = 16 + width + gap;
    move(ui.speed_label, speed_x, l.speed_label, width, 18);
    move(r.speed, speed_x, l.speed, width - 58, control_height);
    move(r.speed_value, speed_x + width - 48, l.speed + (control_height - value_height) / 2, 48, value_height);
    const int direction_x = 16 + (columns - 1) * (width + gap), arrow_width = (width - 6) / 2;
    move(ui.direction_label, direction_x, l.direction_label, width, 18);
    for (int i = 0; i < 2; ++i) {
        move(ui.direction_button[i], direction_x + i * (arrow_width + 6), l.direction, arrow_width,
             control_height);
        visible(ui.direction_button[i], wave);
    }
    for (int i = 0; i < 8; ++i) {
        move(ui.quick_color[i], 16 + i * 36, l.quick, 30, 28);
        visible(ui.quick_color[i], n != 0);
    }
    move(ui.same_color, 416, l.quick, 186, 28);
    visible(ui.same_color, ui.page == 0 && n == 4);
    move(ui.rgb_divider, 16, l.divider, 586, 2);
    move(ui.rgb_preview, 16, l.preview, 586, l.preview_height);
    move(r.picker, 16, l.picker, 586, 26);
    move(r.color, 16, l.color, 586, 25);
    SetWindowTextW(ui.speed_label, ui.page == 0 ? L"Velocidad (1–9)" : L"Velocidad (1–5)");
    if (ui.rgb_zone >= static_cast<int>(n))
        ui.rgb_zone = 0;
    for (size_t i = 0; i < 4; ++i) {
        const int x = 16 + static_cast<int>(i) * 148;
        move(ui.zone_picker[i], x, l.picker, 142, 26);
        move(ui.zone_color[i], x, l.color, 142, 25);
        const bool show = ui.page == 0 && i < n;
        visible(ui.zone_color[i], show);
        visible(ui.zone_picker[i], show);
    }
    sync_rgb_actions();
    fit_window(GetParent(ui.devices));
    InvalidateRect(GetParent(ui.devices), nullptr, TRUE);
}

void populate_mode(int page, const rgb::Mode &m) {
    UiUpdate update;
    auto &r = row_for_page(page);
    r.mode = m.effect;
    select(r.effect, static_cast<int>(rgb::mode_index(m.effect)));
    slider_set(r.brightness, m.brightness);
    slider_set(r.speed, m.speed ? m.speed : 1);
    if (r.direction)
        select(r.direction, static_cast<int>(m.direction));
    if (page == 0) {
        for (size_t i = 0; i < 4; ++i) {
            ui.committed_colors[i] = m.colors[i];
            set_color(ui.zone_color[i], m.colors[i]);
            InvalidateRect(ui.zone_picker[i], nullptr, TRUE);
        }
        sync_keyboard();
    } else {
        ui.committed_colors[page + 3] = m.colors[0];
        set_color(r.color, m.colors[0]);
        InvalidateRect(r.picker, nullptr, TRUE);
        sync_row(r);
    }
}

void populate(const rgb::Preferences &p) {
    ui.draft = p;
    for (int page = 0; page < 3; ++page) {
        auto t = target_for_page(page);
        populate_mode(page, rgb::remembered(p, t, p.devices[page].active.value_or(LedEffect::Direct)));
    }
    if (ui.rgb_preview && IsWindowVisible(ui.rgb_preview))
        InvalidateRect(ui.rgb_preview, nullptr, FALSE);
}

rgb::Mode collect_ui(int page) {
    const auto &r = row_for_page(page);
    auto t = target_for_page(page);
    rgb::Mode m;
    m.effect = r.mode;
    m.brightness = static_cast<unsigned>(slider_pos(r.brightness));
    m.speed = rgb::has_speed(m.effect) ? static_cast<unsigned>(slider_pos(r.speed)) : 0u;
    m.direction = rgb::has_direction(m.effect) ? static_cast<unsigned>(selected(r.direction)) : 0u;
    for (unsigned i = 0; i < rgb::color_count(t, m.effect); ++i)
        m.colors[i] = ui.committed_colors[page == 0 ? i : page + 3];
    (void)rgb::reports(t, m);
    return m;
}

void switch_mode(int page) {
    auto &r = row_for_page(page);
    int next = selected(r.effect);
    if (next < 0 || next >= static_cast<int>(page == 0 ? effects.size() : 4u))
        throw std::invalid_argument("Invalid effect selection");
    if (effects[next] == r.mode)
        return;
    auto t = target_for_page(page);
    rgb::remember(ui.draft, t, collect_ui(page), false);
    auto m = rgb::remembered(ui.draft, t, effects[next]);
    if (page == 0)
        m.brightness = static_cast<unsigned>(slider_pos(r.brightness));
    populate_mode(page, m);
}

void rgb_title(HWND h) {
    ui_status::show(h, ui.failed_rgb ? L"Iluminación sin confirmar" : L"Iluminación aplicada");
}

bool rgb_visible() noexcept {
    return !ui.hardware_page && !ui.cooling_page && !ui.hotkeys_page && !ui.cpu_page && !ui.controls_page;
}
} // namespace app
