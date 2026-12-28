#include "controls_panel.hpp"

namespace controls_panel {

HWND Panel::add(gdi_engine::NativeHostKind kind, const wchar_t *t, DWORD style, int x, int y, int width, int ht,
         int id) {
    auto h = gdi_engine::create_native_control(
        0, kind, t, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(width), px(ht),
        panel, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr,
        dark_ui::theme);
    if (!h)
        throw std::runtime_error("Controls window");
    SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return h;
}

HWND Panel::button(const wchar_t *t, int id, int x, int y, int w,
            gdi_engine::Glyph glyph,
            gdi_engine::ActionIconPainter painter, int h, bool icon_only) {
    gdi_engine::ActionPresentation p;
    p.custom_glyph = glyph;
    p.painter = painter;
    p.show_icon = glyph != gdi_engine::Glyph::Count || painter;
    p.show_text = !icon_only;
    p.layout.icon_size = 18;
    p.layout.padding = 4;
    auto control = gdi_engine::create_action_button(panel, id, t, p);
    if (!control)
        throw std::runtime_error("Controls button");
    gdi_engine::place(control, px(x), px(y), px(w), px(h));
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return control;
}

void Panel::state_button(HWND h, gdi_engine::Glyph glyph, int state,
                  gdi_engine::ActionIconPainter painter, bool icon_only) {
    gdi_engine::ActionPresentation p;
    p.custom_glyph = glyph;
    p.painter = painter;
    p.show_icon = true;
    p.show_text = !icon_only;
    p.layout.icon_size = 18;
    p.layout.padding = 4;
    p.selected = state == 1;
    if (!icon_only)
        p.layout.alignment = gdi_engine::ActionAlignment::Start;
    gdi_engine::set_action_presentation(h, p);
    gdi_engine::set_native_enabled(h, state >= 0);
}

HWND Panel::progress(int id, int x, int y, int w, int h, bool green) {
    gdi_engine::ProgressOptions options;
    options.label = gdi_engine::ProgressLabel::Hidden;
    if (green)
        options.status = gdi_engine::ProgressStatus::Success;
    auto control = gdi_engine::create_progress(panel, id, 0, 100, 0, options);
    if (!control)
        throw std::runtime_error("Controls progress");
    gdi_engine::place(control, px(x), px(y), px(w), px(h));
    return control;
}

void Panel::create(HWND p, HFONT f, HFONT v, int d, int top) {
    parent = p;
    font = f;
    values = v;
    dpi = d;
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = proc;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"PredatorNative.Controls";
    if (!RegisterClassW(&wc))
        throw std::runtime_error("Controls class");
    panel = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, L"",
                            WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, px(top), px(618),
                            px(height()), p, nullptr, wc.hInstance, this);
    if (!panel)
        throw std::runtime_error("Controls panel");
    // Approved design: one battery surface with eight icon-only buttons,
    // two compact display/audio columns, expandable two-by-two performance.
    battery = label(L"—", 83, 9, 121, 30);
    SendMessageW(battery, WM_SETFONT, reinterpret_cast<WPARAM>(values), TRUE);
    battery_flow = label(L"—", 83, 39, 121, 20);
    bar = progress(1120, 28, 60, 562, 6, true);
    battery_detail = label(L"—", 44, 72, 290, 20);
    battery_rate = label(L"—", 347, 72, 85, 20, SS_RIGHT);
    battery_time = label(L"—", 440, 72, 150, 20, SS_RIGHT);
    wifi = button(L"Wi-Fi", wifi_id, 210, 10, 42, gdi_engine::Glyph::Wifi, nullptr, 42, true);
    bt = button(L"Bluetooth", bt_id, 258, 10, 42, gdi_engine::Glyph::Bluetooth, nullptr, 42, true);
    touchpad = button(L"Touchpad", touch_id, 306, 10, 42, gdi_engine::Glyph::Count,
                      gdi_engine::predator_action_icon<dark_ui::PG::OsdTouchpadEnabled>, 42, true);
    mic = button(L"Micrófono", mic_id, 354, 10, 42, gdi_engine::Glyph::Count,
                 gdi_engine::predator_action_icon<dark_ui::PG::OsdMicActive>, 42, true);
    taskbar = button(L"Ocultar automáticamente la barra de tareas", taskbar_id, 402, 10, 42,
                     gdi_engine::Glyph::Taskbar, nullptr, 42, true);
    EnableWindow(taskbar, FALSE);
    night =
        button(L"Luz nocturna", night_id, 450, 10, 42, gdi_engine::Glyph::NightLight, nullptr, 42, true);
    EnableWindow(night, FALSE);
    energy =
        button(L"Ahorro de energía", energy_id, 498, 10, 42, gdi_engine::Glyph::Leaf, nullptr, 42, true);
    EnableWindow(energy, FALSE);
    power = button(L"Alimentación", power_id, 546, 10, 42, gdi_engine::Glyph::Power, nullptr, 42, true);
    label(L"Pantalla", 53, card_top + 8, 155);
    bright_value = label(L"—", 244, card_top + 8, 49, 20, SS_RIGHT);
    bright = add(gdi_engine::NativeHostKind::Slider, L"", TBS_NOTICKS | WS_TABSTOP, 57, slider_y, 220, 26,
                 brightness_id);
    label(L"Audio", 349, card_top + 8, 155);
    volume_value = label(L"—", 506, card_top + 8, 49, 20, SS_RIGHT);
    audio_advanced =
        button(L"Audio avanzado", audio_advanced_id, 558, card_top + 10, 32, gdi_engine::Glyph::Count,
               gdi_engine::predator_action_icon<dark_ui::PG::ActionGear>, 32, true);
    audio_format = label(L"—", 326, card_top + 28, 228, 18, SS_CENTER);
    mute = button(L"Silenciar audio", mute_id, 326, slider_y - 3, 32, gdi_engine::Glyph::Volume, nullptr,
                  32, true);
    volume = add(gdi_engine::NativeHostKind::Slider, L"", TBS_NOTICKS | WS_TABSTOP, 370, slider_y, 220,
                 26, volume_id);
    // Ambos están sobre una tarjeta: sin rectángulo del color del fondo general.
    for (HWND s : {bright, volume})
        gdi_engine::set_slider_style(s, {true, true});
    projection = combo(project_id, 53, combo_y, 240);
    for (auto x : {L"Solo pantalla del PC", L"Duplicar", L"Extender", L"Solo segunda pantalla"})
        append(projection, x);
    output = combo(output_id, 349, combo_y, 241);
    frequency = combo(hz_id, 53, combo2_y, 240);
    append(frequency, L"Consultar frecuencias");
    select(frequency, 0);
    frequency_loading = button(L"Consultando…", drr_id, 53, combo2_y, 240);
    ShowWindow(frequency_loading, SW_HIDE);
    input = combo(input_id, 349, combo2_y, 241);
    performance = button(L"Rendimiento", performance_id, 16, perf_y, 192, gdi_engine::Glyph::Activity);
    devices = button(L"Dispositivos conectados", devices_id, 214, perf_y, 192, gdi_engine::Glyph::Usb);
    button(L"Batería Bluetooth", bt_panel_id, 412, perf_y, 190, gdi_engine::Glyph::Bluetooth);
    layout();
}

void Panel::layout() {
    if (!panel)
        return;
    SetWindowPos(panel, nullptr, 0, 0, px(618), px(height()), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    set(performance, L"Rendimiento");
    state_button(performance, gdi_engine::Glyph::Activity, 0, nullptr, false);
    SendMessageW(parent, settings_panel::layout_changed_message, 0, 0);
    InvalidateRect(panel, nullptr, FALSE);
}
}
