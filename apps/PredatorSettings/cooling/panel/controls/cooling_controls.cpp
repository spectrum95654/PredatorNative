#include "../../cooling_panel.hpp"

namespace cooling_panel {

void Panel::set_thermal(bool on) {
    if (!panel || thermal_view == on)
        return;
    thermal_view = on;
    for (HWND c = GetWindow(panel, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
        if (c != range && std::find(mode_buttons.begin(), mode_buttons.end(), c) == mode_buttons.end())
            ShowWindow(c, on ? SW_HIDE : SW_SHOW);
    sync();
}

gdi_engine::ActionPresentation Panel::mode_presentation(int i) const {
    gdi_engine::ActionPresentation p;
    const gdi_engine::ActionIconPainter painters[] = {
        gdi_engine::predator_action_icon<dark_ui::PG::CoolingAuto>,
        gdi_engine::predator_action_icon<dark_ui::PG::RgbLabelSpeed>,
        gdi_engine::predator_action_icon<dark_ui::PG::CoolingManual>,
        gdi_engine::predator_action_icon<dark_ui::PG::CoolingThermal>};
    p.painter = painters[i];
    p.layout.icon_size = 20;
    p.layout.gap = 6;
    p.layout.padding = 4;
    p.selected = i == mode_selection;
    return p;
}

int Panel::selected_mode() const noexcept {
    return mode_selection;
}

void Panel::select_mode() {
    auto m = state ? predator::cooling::mode(state->behavior) : std::nullopt;
    mode_selection = thermal_view ? 3 : m ? static_cast<int>(*m) : -1;
    for (int i = 0; i < 4; ++i)
        if (mode_buttons[i])
            gdi_engine::set_action_presentation(mode_buttons[i], mode_presentation(i));
}

void Panel::enable(bool b) {
    blocked = b;
    auto set_enabled = [](HWND h, bool v) {
        if ((IsWindowEnabled(h) != FALSE) != v)
            EnableWindow(h, v);
    };
    for (auto c : mode_buttons)
        set_enabled(c, thermal_view || !blocked);
    for (int i = 0; i < 2; ++i) {
        set_enabled(sliders[i], !blocked && channel_manual(i));
        set_enabled(edits[i], !blocked && channel_manual(i));
        set_enabled(autos[i], !blocked && manual_values());
    }
}

void Panel::sync() {
    if (!panel)
        return;
    updating = true;
    RECT rc{};
    GetClientRect(panel, &rc);
    const int actual = thermal_view ? px(mode_height) : (viewport > 0 ? viewport : px(height()));
    if (rc.bottom != actual)
        SetWindowPos(panel, nullptr, 0, 0, rc.right, actual, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    update_history_hint();
    select_mode();
    for (int i = 0; i < 2; ++i) {
        const auto v = i ? gpu : cpu;
        SetWindowPos(rpm_labels[i], nullptr, px(26 + 296 * i), px(rpm_top + 2), px(55),
                     px(manual() ? 22 : 30), SWP_NOZORDER | SWP_NOACTIVATE);
        SetWindowPos(rpms[i], nullptr, px(89 + 296 * i), px(rpm_top + 2), px(205), px(manual() ? 22 : 30),
                     SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(sliders[i], TBM_SETPOS, TRUE, v);
        SetWindowTextW(edits[i], manual() && !manual_values() ? L"—" : std::to_wstring(v).c_str());
        for (auto c : {labels[i], sliders[i], edits[i], autos[i], auto_labels[i]})
            ShowWindow(c, !thermal_view && manual() ? SW_SHOW : SW_HIDE);
    }
    enable(blocked);
    for (auto a : autos)
        InvalidateRect(a, nullptr, FALSE);
    InvalidateRect(panel, nullptr, TRUE);
    updating = false;
}
} // namespace cooling_panel
