// Creación de la ventana y bucle de mensajes.
#include "app/app.hpp"

namespace app {
void make_ui(HWND h) {
    auto stored = preferences_store::load();
    ui.dark = windows_theme::read_dark().value_or(false);
    dark_ui::set_theme(ui.dark);
    gdi_engine::set_window_theme(h, ui.dark);
    gdi_engine::set_container_background(h, dark_ui::bg);
    ui.font = gdi_engine::create_font(ui.dpi, dark_ui::text_px);
    ui.heading = gdi_engine::create_font(ui.dpi, dark_ui::text_px);
    ui.help = gdi_engine::create_font(ui.dpi, dark_ui::help_px);
    ui.value_font = gdi_engine::create_font(ui.dpi, dark_ui::value_px);
    ui.battery_font = gdi_engine::create_font(ui.dpi, dark_ui::battery_px);

    if (!ui.font || !ui.heading || !ui.help || !ui.value_font || !ui.battery_font)
        throw std::runtime_error("Cannot create font");
    ui.header_icon = static_cast<HICON>(
        LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, px(22), px(22), 0));
    ui.header_title = L"PredatorNative";
    const gdi_engine::HeaderButton buttons[] = {
        {900, L"Tema", gdi_engine::HeaderCommand::Action,
         [](HDC dc, RECT r, COLORREF ink, COLORREF paper, void *) {
             gdi_engine::draw_list_glyph(
                 dc, ui.dark ? gdi_engine::ListGlyph::Sun : gdi_engine::ListGlyph::Moon, r, ink, paper);
         }},
        {901, L"Créditos", gdi_engine::HeaderCommand::Action,
         [](HDC dc, RECT r, COLORREF ink, COLORREF paper, void *) {
             gdi_engine::predator_action_icon<dark_ui::PG::ActionInfo>(dc, r, ink, paper);
         }},
        {0, L"Cerrar", gdi_engine::HeaderCommand::Close}};
    gdi_engine::HeaderConfig cfg;
    cfg.title = ui.header_title.c_str();
    cfg.icon = ui.header_icon;
    cfg.buttons = buttons;
    cfg.count = 3;
    cfg.dark = ui.dark;
    if (!ui.header.create(h, cfg))
        throw std::runtime_error("Cannot create GDIEngine header");
    ui.header.place(px(settings::layout::width), ui.dpi);
    ui.header.set_right_text(L"--:--", 48);

    const wchar_t *modules[] = {L"Iluminación", L"Refrigeración", L"Sistema",
                                L"Perfiles",    L"Energía CPU",   L"Controles"};
    int pos = 0;
    for (int i : {5, 3, 1, 0, 4, 2}) {
        ui.modules[i] =
            control(h, L"BUTTON", modules[i], BS_OWNERDRAW | WS_TABSTOP, 16 + 98 * pos++,
                    settings::layout::navigation_top, 96, settings::layout::navigation_height, MODULE + i);
    }
    ui.collect_rgb_controls = true;
    ui.devices = control(h, WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS | TCS_FIXEDWIDTH, 16,
                         settings::layout::devices_y, 586, 34, DEVICES);
    for (auto n : {L"Teclado", L"Botón de perfiles", L"Logotipo de la tapa"}) {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<wchar_t *>(n);
        if (TabCtrl_InsertItem(ui.devices, TabCtrl_GetItemCount(ui.devices), &item) == -1)
            throw std::runtime_error("Cannot create device tab");
    }
    TabCtrl_SetCurSel(ui.devices, 0);
    TabCtrl_SetItemSize(ui.devices, px(193), px(30));
    dark_ui::rgb_tabs(ui.devices);
    ui.rgb_divider = control(h, L"STATIC", L"", SS_ETCHEDHORZ, 16, 273, 488, 2);
    ui.effect_label = control(h, L"STATIC", L"Efecto", 0, 16, 109, 244, 18);
    ui.speed_label = control(h, L"STATIC", L"Velocidad", 0, 16, 161, 244, 18);
    ui.brightness_label = control(h, L"STATIC", L"Brillo (%)", 0, 16, 211, 370, 18);
    ui.direction_label = control(h, L"STATIC", L"Dirección", 0, 16, 286, 244, 18);
    make_row(h, ui.keyboard, 200, true);
    make_row(h, ui.aux[0], 201, false);
    make_row(h, ui.aux[1], 202, false);
    ui.rgb_preview = control(h, L"STATIC", L"Vista de zonas", SS_OWNERDRAW | SS_NOTIFY, 16, 281, 586, 116, RGB_PREVIEW);
    for (auto pair :
         {std::pair<HWND, gdi_engine::ActionIconPainter>{
              ui.effect_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelEffects>},
          {ui.brightness_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelBrightness>},
          {ui.speed_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelSpeed>},
          {ui.direction_label, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelDirection>}})
        if (!gdi_engine::attach_painted_label(pair.first, {false, pair.second}))
            throw std::runtime_error("RGB label");
    for (size_t i = 0; i < 4; ++i) {
        int x = 16 + static_cast<int>(i) * 148;
        ui.zone_picker[i] = control(h, L"BUTTON", L"Elegir color", BS_OWNERDRAW | WS_TABSTOP, x, 303, 118, 32,
                                    PICK_ZONE + static_cast<int>(i));
        ui.zone_color[i] = control(h, L"EDIT", L"", ES_UPPERCASE | WS_TABSTOP | ES_CENTER, x, 337, 118, 25, 0,
                                   WS_EX_CLIENTEDGE);
        SendMessageW(ui.zone_color[i], EM_SETLIMITTEXT, 6, 0);
    }
    make_rgb_extras(h);
    // General RGB switch belongs above the device selector.
    auto general =
        control(h, L"STATIC", L"Iluminación general", 0, 16, settings::layout::rgb_actions_y + 5, 405, 23);
    SendMessageW(general, WM_SETFONT, reinterpret_cast<WPARAM>(ui.heading), TRUE);
    if (!gdi_engine::attach_painted_label(
            general, {false, gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelBrightness>}))
        throw std::runtime_error("RGB label");
    ui.rgb_power = control(h, L"BUTTON", L"Iluminación general", BS_OWNERDRAW | WS_TABSTOP, 562,
                           settings::layout::rgb_actions_y + 3, 40, 24, RGB_POWER);
    ui.collect_rgb_controls = false;

    ui.cooling.history.close_on_blur = stored.cooling_close_on_blur;
    ui.saved = stored.lighting;
    ui.rgb_unsaved = false;
    populate(ui.saved);
    ui.ready = true;
    DWORD_PTR last = 0;
    if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr))
        SendMessageTimeoutW(host, predator_ipc::page_get_message, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 150,
                            &last);
    show_page(h, last >= 1 && last <= 6 ? static_cast<int>(last - 1) : 5, 0, true);
}

int gui(HINSTANCE inst) {
    LARGE_INTEGER startup_begin{}, startup_freq{};
    QueryPerformanceCounter(&startup_begin);
    QueryPerformanceFrequency(&startup_freq);
    Handle gate{CreateMutexW(nullptr, FALSE, predator_ipc::gui_gate)};
    if (!gate.h)
        throw std::runtime_error("Cannot create instance gate");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (auto h = FindWindowW(predator_ipc::gui_window, nullptr))
            PostMessageW(h, WM_CLOSE, 0, 0);
        return 0;
    }
    ui.dpi = static_cast<int>(GetDpiForSystem());
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = predator_ipc::gui_window;
    if (!RegisterClassW(&wc))
        throw std::runtime_error("RegisterClass failed");
    RECT rect{0, 0, px(settings::layout::width), px(settings::layout::rgb_height)};
    DWORD style = WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&rect, style, FALSE, WS_EX_TOOLWINDOW | WS_EX_TOPMOST);
    HWND h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, L"PredatorNative", style,
                             CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
                             nullptr, nullptr, inst, nullptr);
    if (!h) {
        if (ui.worker.joinable())
            ui.worker.join();
        settings_panel::join();
        ui.hotkeys.join_for_shutdown();
        if (ui.font)
            DeleteObject(ui.font);
        if (ui.heading)
            DeleteObject(ui.heading);
        if (ui.help)
            DeleteObject(ui.help);
        if (ui.value_font)
            DeleteObject(ui.value_font);
        if (ui.battery_font)
            DeleteObject(ui.battery_font);
        if (ui.header_icon)
            DestroyIcon(ui.header_icon);
        return 2;
    }
    gdi_engine::apply_window_frame(h, ui.dark);
    fit_window(h);
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);
    {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        if (startup_freq.QuadPart) {
            wchar_t msg[128]{};
            swprintf_s(msg, L"PredatorNative: first paint %.1f ms\n",
                       1000.0 * (now.QuadPart - startup_begin.QuadPart) / startup_freq.QuadPart);
            OutputDebugStringW(msg);
        }
    }
    queue_visible_refresh(h);
    const bool activated = predator::restore_window(h);
    if (activated) {
        SetActiveWindow(h);
        ui.activation_armed = true;
    }
    MSG m{};
    int exit_code = 0;
    // Wait for either a native thread to finish or a window message. No polling
    // and no posted completion; results are read only after join.
    for (;;) {
        HANDLE handles[3]{};
        int kinds[3]{};
        DWORD count = 0;
        if (ui.worker.joinable()) {
            handles[count] = ui.worker.native_handle();
            kinds[count++] = 0;
        }
        if (auto worker = settings_panel::worker_handle()) {
            handles[count] = worker;
            kinds[count++] = 1;
        }
        if (auto worker = ui.hotkeys.worker_handle()) {
            handles[count] = worker;
            kinds[count++] = 2;
        }
        auto wait = MsgWaitForMultipleObjectsEx(count, handles, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wait >= WAIT_OBJECT_0 && wait < WAIT_OBJECT_0 + count) {
            try {
                const int kind = kinds[wait - WAIT_OBJECT_0];
                if (kind == 0)
                    finish_work(h);
                else {
                    if (kind == 1)
                        settings_panel::finish();
                    else
                        ui.hotkeys.done();
                    timer_display();
                    if (ui.close_pending)
                        finish_close(h);
                    else {
                        sync_settings();
                        arm_rgb(h);
                        if (ui.cooling_pending && !ui.busy())
                            pump_cooling(h);
                        else
                            arm_cooling(h);
                    }
                }
            } catch (const std::exception &) {
                if (ui.close_pending) {
                    DestroyWindow(h);
                    exit_code = 2;
                    break;
                }
                ui_status::show(h, L"No se pudo completar la operación");
            }
            continue;
        }
        if (wait != WAIT_OBJECT_0 + count) {
            exit_code = 2;
            break;
        }
        if (!PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
            continue;

        if ((m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) ||
            (m.message == WM_SYSKEYDOWN && m.wParam == VK_F4 && (m.lParam & (1L << 29)))) {
            PostMessageW(h, WM_CLOSE, 0, 0);
            continue;
        }
        if (m.message == WM_QUIT) {
            exit_code = static_cast<int>(m.wParam);
            break;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && ui.cooling.index(m.hwnd) >= 0) {
            queue_cooling(h, ui.cooling.request_speed(m.hwnd, true, true));
            continue;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN &&
            (numeric_page(m.hwnd) >= 0 || color_index(m.hwnd) >= 0)) {
            try {
                if (numeric_page(m.hwnd) >= 0)
                    commit_number(h, m.hwnd);
                else
                    commit_color(h, m.hwnd, true);
            } catch (const std::exception &) {
                ui_status::show(h, L"No se pudo completar la operación");
            }
            continue;
        }
        const auto previous_focus = GetFocus();
        gdi_engine::update_focus_input(m);
        if (!(ui.picker.hwnd() && IsDialogMessageW(ui.picker.hwnd(), &m)) && !IsDialogMessageW(h, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        // Tab navigation must reveal a focused control in the scrolled System panel.
        if (ui.ready && ui.hardware_page && ui.system_content > ui.system_viewport &&
            previous_focus != GetFocus()) {
            auto focus = GetFocus(), panel = settings_panel::window();
            if (focus && panel && IsChild(panel, focus)) {
                RECT r{};
                GetWindowRect(focus, &r);
                MapWindowPoints(HWND_DESKTOP, h, reinterpret_cast<POINT *>(&r), 2);
                RECT c{};
                GetClientRect(h, &c);
                if (r.top < px(settings::layout::panel_top))
                    scroll_system(h, ui.system_scroll + r.top - px(settings::layout::panel_top));
                else if (r.bottom > c.bottom)
                    scroll_system(h, ui.system_scroll + r.bottom - c.bottom);
            }
        }
    }
    if (ui.worker.joinable())
        ui.worker.join();
    settings_panel::join();
    ui.hotkeys.join_for_shutdown();
    if (IsWindow(h))
        DestroyWindow(h);
    ui.controls.flush_tasks();
    if (ui.font)
        DeleteObject(ui.font);
    if (ui.heading)
        DeleteObject(ui.heading);
    if (ui.help)
        DeleteObject(ui.help);
    if (ui.value_font)
        DeleteObject(ui.value_font);
    if (ui.battery_font)
        DeleteObject(ui.battery_font);
    if (ui.header_icon)
        DestroyIcon(ui.header_icon);
    return exit_code;
}
} // namespace app
