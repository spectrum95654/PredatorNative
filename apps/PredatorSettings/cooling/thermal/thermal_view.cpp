#include "thermal_panel.hpp"

namespace thermal_panel {

// Adapt hardware-domain curves to the engine's bounded UI model. Persistence,
// interpolation for actual fan commands and IPC remain in PredatorNative.
gdi_engine::ThermalCurve Panel::graphic_curve(const thermal_model::Curve &input) {
    gdi_engine::ThermalCurve c;
    if (!thermal_model::valid_curve(input))
        return c;
    c.count = input.size();
    for (size_t i = 0; i < c.count; ++i)
        c.points[i] = {input[i].t, input[i].v};
    return c;
}

thermal_model::Curve Panel::model_curve(const gdi_engine::ThermalCurve &input) {
    if (!input.valid())
        throw std::runtime_error("Invalid editor curve");
    thermal_model::Curve out;
    out.reserve(input.count);
    for (size_t i = 0; i < input.count; ++i)
        out.push_back({input.points[i].t, input.points[i].v});
    return out;
}

void Panel::paint_history(HDC dc, RECT bounds, unsigned dpi, HFONT font, const gdi_engine::Theme &theme,
                          void *context) noexcept {
    auto &self = *static_cast<Panel *>(context);
    if (self.history)
        gdi_engine::temperature_chart(dc, bounds, dpi, font, theme, *self.history, GetTickCount64());
}

void Panel::update_markers() {
    if (!graph)
        return;
    const auto c = gdi_engine::thermal_curve_palette;
    std::array<gdi_engine::CurveMarker, 3> markers{
        {{L"CPU", readings.cpu, readings.cpu_percent, 127, c.cpu, 0},
         {L"GPU", readings.gpu, readings.gpu_percent, 127, c.gpu, 1},
         {L"Sistema", readings.system, 127, 127, c.system, -1}}};
    gdi_engine::set_curve_editor_markers(graph, markers);
}

void Panel::sync_graph() {
    if (!graph)
        return;
    const auto &p = profile();
    gdi_engine::set_curve_editor(graph, graphic_curve(p.cpu), graphic_curve(p.gpu), gpu_selected,
                                 p.channels);
    update_markers();
}

LRESULT CALLBACK Panel::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto self = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_NCCREATE) {
        self = static_cast<Panel *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (self) {
        switch (m) {
        case WM_ERASEBKGND:
            return dark_ui::erase(h, w);
        case WM_SIZE:
            if (self->graph)
                self->layout_options();
            return 0;
        case WM_TIMER:
            if (w == monitor_timer) {
                self->tick();
                return 0;
            }
            break;
        case WM_DESTROY:
            KillTimer(h, monitor_timer);
            RemovePropW(GetParent(h), thermal_runtime::view_name);
            break;
        case WM_COMMAND:
            self->command(LOWORD(w), HIWORD(w));
            return 0;
        case WM_DRAWITEM: {
            auto &d = *reinterpret_cast<DRAWITEMSTRUCT *>(l);
            if (d.CtlID == gear_id || d.CtlID == channel_id || d.CtlID == gpu_channel_id ||
                d.CtlID == view_curve_id || d.CtlID == view_history_id) {
                const bool on = d.CtlID == gear_id         ? self->expanded
                                : d.CtlID == view_curve_id ? !self->history_view
                                : d.CtlID == view_history_id
                                    ? self->history_view
                                    : (d.CtlID == gpu_channel_id) == self->gpu_selected;
                using namespace gdi_engine;
                const auto colors = thermal_curve_palette;
                if (d.CtlID == gear_id)
                    paint_host_choice(d, on, nullptr, predator_action_icon<PredatorGlyph::ActionGear>,
                                      dark_ui::fg);
                else if (d.CtlID == view_curve_id || d.CtlID == view_history_id)
                    paint_host_choice(d, on, nullptr,
                                      d.CtlID == view_curve_id ? host_glyph_icon<Glyph::CurveEditor>
                                                               : host_glyph_icon<Glyph::HistoryChart>,
                                      on ? dark_ui::blue : dark_ui::fg);
                else
                    paint_host_choice(d, on, d.CtlID == channel_id ? L"CPU" : L"GPU", nullptr,
                                      d.CtlID == channel_id ? colors.cpu : colors.gpu);
                return TRUE;
            }
            if (d.CtlID == toggle_id) {
                using namespace gdi_engine;
                const bool running = active();
                paint_host_choice(d, running, nullptr,
                                  running ? predator_action_icon<PredatorGlyph::ActionStop>
                                          : host_glyph_icon<Glyph::Play>,
                                  running ? dark_ui::blue : dark_ui::fg);
                return TRUE;
            }
            if (d.CtlID == cpu_auto_id || d.CtlID == gpu_auto_id) {
                gdi_engine::paint_host_toggle(
                    d, !(self->profile().channels & (d.CtlID == cpu_auto_id ? 1u : 2u)));
                return TRUE;
            }
            break;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN:
            return dark_ui::colors(m, w, l);
        }
    }
    return DefWindowProcW(h, m, w, l);
}

void Panel::create(HWND parent, HFONT f, HFONT title, HFONT hint, int d, int top) {
    font = f;
    heading = title;
    help = hint;
    dpi = d;
    draft = preferences_store::load().thermal;
    auto inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.hInstance = inst;
    wc.hbrBackground = nullptr;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"PredatorNative.ThermalPanel";
    if (!RegisterClassW(&wc))
        throw std::runtime_error("Thermal panel class");
    panel = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN, 0,
                            px(top), px(predator::settings::layout::width), px(height()), parent, nullptr,
                            inst, this);
    if (!panel)
        throw std::runtime_error("Thermal panel");
    profile_label = add(L"STATIC", L"", SS_ENDELLIPSIS, 16, 0, 98, 28);
    SendMessageW(profile_label, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
    add(L"STATIC", L"CPU AUTO", 0, 114, 0, 68, 28);
    cpu_auto = add(L"BUTTON", L"CPU AUTO", BS_OWNERDRAW | WS_TABSTOP, 182, 4, 40, 20, cpu_auto_id);
    add(L"STATIC", L"GPU AUTO", 0, 226, 0, 70, 28);
    gpu_auto = add(L"BUTTON", L"GPU AUTO", BS_OWNERDRAW | WS_TABSTOP, 296, 4, 40, 20, gpu_auto_id);
    toggle = add(L"BUTTON", L"Iniciar", BS_OWNERDRAW | WS_TABSTOP, 340, 0, 32, 28, toggle_id);
    edit_label = add(L"STATIC", L"Editar", 0, 376, 0, 30, 28);
    channel_cpu = add(L"BUTTON", L"CPU", BS_OWNERDRAW | WS_TABSTOP, 418, 0, 32, 28, channel_id);
    channel_gpu = add(L"BUTTON", L"GPU", BS_OWNERDRAW | WS_TABSTOP, 456, 0, 32, 28, gpu_channel_id);
    view_curve = add(L"BUTTON", L"Curvas", BS_OWNERDRAW | WS_TABSTOP, 494, 0, 32, 28, view_curve_id);
    view_history =
        add(L"BUTTON", L"Historial", BS_OWNERDRAW | WS_TABSTOP, 532, 0, 32, 28, view_history_id);
    gear = add(L"BUTTON", L"Ajustes térmicos", BS_OWNERDRAW | WS_TABSTOP, 570, 0, 32, 28, gear_id);
    auto opt = [&](const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h,
                   int id = 0) {
        auto c = add(cls, text, style, x, y, w, h, id);
        options.push_back(c);
        return c;
    };
    const int profile_w = text_width(L"Perfil térmico"), profile_x = 16 + profile_w + 6;
    constexpr int profile_box = 180;
    opt(L"STATIC", L"Perfil térmico", 0, 16, 34, profile_w, 30);
    slot = opt(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, profile_x, 34, profile_box, 180, slot_id);
    name =
        add(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, profile_x, 34, profile_box, 30, name_id);
    SendMessageW(name, EM_SETLIMITTEXT, 32, 0);
    ShowWindow(name, SW_HIDE);
    SetWindowSubclass(slot, slot_proc, 1, reinterpret_cast<DWORD_PTR>(this));
    SetWindowSubclass(name, rename_proc, 1, reinterpret_cast<DWORD_PTR>(this));
    save = opt(L"BUTTON", L"Guardar", WS_TABSTOP, 487, 34, 115, 30, save_id);
    gdi_engine::set_action_presentation(save, dark_ui::action_presentation<dark_ui::PG::ActionSave>());
    // Cuatro ajustes en una fila: recuadros iguales con lo que dejan libre los nombres.
    constexpr const wchar_t *titles[]{L"Periodo", L"Filtro de picos", L"Histéresis", L"Resolución"};
    constexpr int label_gap = 4, group_gap = 10;
    int used = 4 * label_gap + 3 * group_gap;
    for (auto t : titles)
        used += text_width(t);
    const int box = (586 - used) / 4;
    int x = 16;
    auto param = [&](const wchar_t *t, int id, int list_height) {
        const int label_width = text_width(t);
        opt(L"STATIC", t, 0, x, 70, label_width, 30);
        auto c = opt(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, x + label_width + label_gap, 70, box,
                     list_height, id);
        x += label_width + label_gap + box + group_gap;
        return c;
    };
    minutes = param(titles[0], interval_id, 240);
    for (auto v : thermal_model::intervals)
        append(minutes, v < 60 ? std::to_wstring(v) + L" s" : std::to_wstring(v / 60) + L" min");
    rise = param(titles[1], rise_id, 220);
    for (auto v : thermal_model::rise_delays)
        append(rise, std::to_wstring(v) + L" s");
    hysteresis = param(titles[2], hyst_id, 240);
    for (unsigned v = 1; v <= thermal_model::max_hysteresis; ++v)
        append(hysteresis, std::to_wstring(v) + L" °C");
    quant = param(titles[3], quant_id, 150);
    for (auto v : thermal_model::quantizers)
        append(quant, std::to_wstring(v) + L" %");
    graph = gdi_engine::create_curve_editor(panel, graph_id, graphic_curve(profile().cpu),
                                            graphic_curve(profile().gpu));
    if (!graph)
        throw std::runtime_error("Thermal graph");
    SendMessageW(graph, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    sync();
    layout_options();
    update_view();
    refresh_state();
}
}
