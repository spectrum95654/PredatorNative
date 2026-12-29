#include "../../../cpu_energy.hpp"

namespace cpu_energy {

void Panel::create(HWND parent, HFONT f, int d, int top) {
    font = f;
    dpi = d;
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = proc;
    wc.hbrBackground = nullptr;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"PredatorNative.CpuEnergy";
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("CPU panel class");
    panel = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, L"", WS_CHILD | WS_CLIPCHILDREN, 0,
                            px(top), px(predator::settings::layout::width), px(height), parent, nullptr,
                            wc.hInstance, this);
    if (!panel)
        throw std::runtime_error("CPU panel");
    const wchar_t *names[] = {L"Estado Min [%]",  L"Estado Max [%]", L"EPP [%]",       L"Núcleos Min [%]",
                              L"Núcleos Max [%]", L"Turbo Boost",    L"Tareas cortas", L"Tareas largas"};
    int label_width = 0;
    HDC dc = GetDC(panel);
    if (dc) {
        auto old = SelectObject(dc, font);
        auto measure = [&](const wchar_t *t) {
            SIZE z{};
            GetTextExtentPoint32W(dc, t, lstrlenW(t), &z);
            label_width = (std::max)(label_width, MulDiv(z.cx, 96, dpi) + 2);
        };
        measure(L"Perfil energético");
        for (auto t : names)
            measure(t);
        SelectObject(dc, old);
        ReleaseDC(panel, dc);
    } else
        label_width = 112;
    const int start = 16 + label_width + 6, cell = (602 - start - 18) / 4, step = cell + 6;
    add(L"STATIC", L"Perfil energético", SS_RIGHT, 16, 0, label_width, 30);
    combo = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, start, 0, 602 - start, 240, 1);
    for (auto n : cpu_presets::names)
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
    source_labels[0] = add(L"STATIC", L"CA", SS_CENTER, start, 36, cell * 2 + 6, 18);
    source_labels[1] = add(L"STATIC", L"Batería", SS_CENTER, start + step * 2, 36, cell * 2 + 6, 18);
    for (int j = 0; j < 4; ++j)
        add(L"STATIC", j % 2 ? L"P-Core" : L"E-Core", SS_CENTER, start + step * j, 60, cell, 18);
    const wchar_t *boost[] = {L"Deshabilitado",        L"Habilitado",         L"Agresivo",
                              L"Eficiente habilitado", L"Eficiente agresivo", L"Agresivo garantizado",
                              L"Eficiente agresivo garantizado"};
    const wchar_t *sched[] = {L"Todos",  L"Solo P",     L"Preferir P",
                              L"Solo E", L"Preferir E", L"Automático"};
    for (int r = 0; r < 8; ++r) {
        int y = first_row + r * row_step;
        add(L"STATIC", names[r], SS_RIGHT, 16, y, label_width, 23);
        if (r < 5)
            for (int j = 0; j < 4; ++j) {
                int i = r * 4 + j;
                field_bounds[i] = {px(start + step * j), px(y), px(start + step * j + cell), px(y + 23)};
                auto c = fields[i] = add(L"EDIT", L"", ES_NUMBER | ES_CENTER | WS_TABSTOP,
                                         start + step * j, y, cell - 20, 23);
                SendMessageW(c, EM_SETLIMITTEXT, 3, 0);
                spins[i] = gdi_engine::attach_numeric_stepper(c, 31000 + i, 0, 100);
                if (!spins[i])
                    throw std::runtime_error("CPU stepper");
                gdi_engine::place_numeric_stepper(
                    c, {px(start + step * j), px(y), px(start + step * j + cell), px(y + 23)});
            }
        else
            for (int j = 0; j < 2; ++j) {
                int i = 20 + (r - 5) * 2 + j;
                field_bounds[i] = {px(start + step * 2 * j), px(y),
                                   px(start + step * 2 * j + cell * 2 + 6), px(y + 23)};
                auto c = fields[i] = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP,
                                         start + step * 2 * j, y, cell * 2 + 6, 180);
                for (int k = 0; k < (r == 5 ? 7 : 6); ++k)
                    SendMessageW(c, CB_ADDSTRING, 0,
                                 reinterpret_cast<LPARAM>(r == 5 ? boost[k] : sched[k]));
            }
    }
    error_label = add(L"STATIC", L"", SS_CENTER | SS_NOPREFIX, 16, error_y, 586, 18);
    reset = add(L"BUTTON", L"Restablecer", WS_TABSTOP, 16, buttons_y, 130, 26, 2);
    copy_button = add(L"BUTTON", L"Copiar de perfil", WS_TABSTOP, 152, buttons_y, 150, 26, 4);
    apply_button = add(L"BUTTON", L"Aplicar cambios", WS_TABSTOP, 432, buttons_y, 170, 26, 3);
    gdi_engine::set_action_presentation(reset, dark_ui::action_presentation<dark_ui::PG::ActionReset>());
    gdi_engine::set_action_presentation(copy_button,
                                        dark_ui::action_presentation<dark_ui::PG::ActionImport>());
    gdi_engine::set_action_presentation(apply_button,
                                        dark_ui::action_presentation<dark_ui::PG::ActionCheck>());
}
} // namespace cpu_energy
