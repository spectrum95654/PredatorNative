#include "../../../cpu_energy.hpp"

namespace cpu_energy {

// The values remain in the original HWNDs for reads and writes. In locked mode
// the panel presents a read-only value cell using the engine's shared paint primitives.
void Panel::paint_locked(HDC dc) {
    auto t = gdi_engine::theme_for_window(panel);
    auto dark = gdi_engine::inherited_dark(panel).value_or(false);
    gdi_engine::DrawContext c(dc, dpi, t);
    for (unsigned i = 0; i < 26; ++i) {
        if (!fields[i] || editable(i))
            continue;
        auto r = field_bounds[i];
        if (!RectVisible(dc, &r))
            continue;
        const auto kind = cpu_presets::dynamic(i) ? gdi_engine::ReadonlyValueKind::Dynamic
                                                  : gdi_engine::ReadonlyValueKind::Preset;
        wchar_t value[128]{};
        if (i < 20)
            GetWindowTextW(fields[i], value, 128);
        else {
            auto index = SendMessageW(fields[i], CB_GETCURSEL, 0, 0);
            if (index >= 0 && SendMessageW(fields[i], CB_GETLBTEXTLEN, index, 0) < 128)
                SendMessageW(fields[i], CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(value));
        }
        gdi_engine::paint_readonly_value(dc, r, dpi, t, font, value, kind, dark);
    }
    const auto live_ink =
        gdi_engine::readonly_value_colors(t, dark, gdi_engine::ReadonlyValueKind::Dynamic).ink;
    const auto preset_ink =
        gdi_engine::readonly_value_colors(t, dark, gdi_engine::ReadonlyValueKind::Preset).ink;
    c.text({px(190), px(buttons_y), px(310), px(buttons_y + 26)}, L"Dinámico", font, live_ink,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    c.text({px(310), px(buttons_y), px(428), px(buttons_y + 26)}, L"Predefinido", font, preset_ink,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void Panel::refresh_live() {
    if (!panel || !IsWindowVisible(panel))
        return;
    try {
        auto scheme = active();
        for (unsigned i = 0; i < 20; ++i)
            if (cpu_presets::dynamic(i)) {
                auto g = id(i);
                DWORD n = 0;
                auto rc = ac(i) ? PowerReadACValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n)
                                : PowerReadDCValueIndex(nullptr, &scheme, &cpu_power::subgroup, &g, &n);
                auto text = rc == ERROR_SUCCESS && n <= 100 ? std::to_wstring(n) : L"—";
                wchar_t old[16]{};
                GetWindowTextW(fields[i], old, 16);
                if (text != old) {
                    SetWindowTextW(fields[i], text.c_str());
                    InvalidateRect(panel, &field_bounds[i], FALSE);
                }
            }
    } catch (...) {
        for (unsigned i = 0; i < 20; ++i)
            if (cpu_presets::dynamic(i)) {
                SetWindowTextW(fields[i], L"—");
                InvalidateRect(panel, &field_bounds[i], FALSE);
            }
    }
}
} // namespace cpu_energy
