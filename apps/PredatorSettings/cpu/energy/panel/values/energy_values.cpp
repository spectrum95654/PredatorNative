#include "../../../cpu_energy.hpp"

namespace cpu_energy {

Values Panel::displayed() const {
    return selected == 0  ? defaults
           : selected < 7 ? cpu_presets::presets[selected]
                          : config.custom[selected - 7];
}

bool Panel::editable(unsigned i) const noexcept {
    return ready && selected >= 7 && !cpu_presets::dynamic(i);
}

void Panel::populate() {
    auto v = displayed();
    bool edit = ready && selected >= 7;
    for (unsigned i = 0; i < 26; ++i) {
        const bool enabled = editable(i);
        if (!cpu_presets::dynamic(i)) {
            if (i < 20)
                SetWindowTextW(fields[i],
                               selected == 0 && !defaults_valid ? L"" : std::to_wstring(v[i]).c_str());
            else
                SendMessageW(fields[i], CB_SETCURSEL,
                             selected == 0 && !defaults_valid ? static_cast<WPARAM>(-1) : v[i], 0);
        }
        gdi_engine::set_native_enabled(fields[i], enabled);
        gdi_engine::set_native_visible(fields[i], enabled);
        if (i < 20) {
            gdi_engine::set_native_enabled(spins[i], enabled);
            gdi_engine::set_native_visible(spins[i], enabled);
        }
        InvalidateRect(panel, &field_bounds[i], TRUE);
    }
    gdi_engine::set_native_enabled(reset, edit && defaults_valid);
    gdi_engine::set_native_enabled(apply_button, ready && (selected != 0 || defaults_valid));
}

Values Panel::collect() {
    auto v = displayed();
    if (selected < 7)
        return v;
    for (unsigned i = 0; i < 26; ++i) {
        if (cpu_presets::dynamic(i))
            continue;
        if (i < 20) {
            wchar_t b[16]{};
            GetWindowTextW(fields[i], b, 16);
            auto p = cpu_power_model::percent_text(b);
            if (!p)
                throw std::runtime_error("CPU percentage");
            v[i] = *p;
        } else {
            auto n = SendMessageW(fields[i], CB_GETCURSEL, 0, 0);
            if (n < 0)
                throw std::runtime_error("CPU selection");
            v[i] = static_cast<unsigned>(n);
        }
    }
    if (!cpu_presets::valid(v))
        throw std::runtime_error("CPU limits");
    return v;
}

void Panel::command(int code, int notification) {
    if (code == 1 && notification == CBN_SELCHANGE) {
        if (selected >= 7) {
            try {
                config.custom[selected - 7] = collect();
            } catch (...) {}
        }
        auto n = SendMessageW(combo, CB_GETCURSEL, 0, 0);
        if (n >= 0 && n < 9)
            selected = static_cast<unsigned>(n);
        populate();
    } else if (code == 2 && notification == BN_CLICKED && selected >= 7 && defaults_valid) {
        config.custom[selected - 7] = defaults;
        populate();
    } else if (code == 3 && notification == BN_CLICKED && ready) {
        auto v = collect();
        auto next = config;
        next.selected = selected;
        if (selected >= 7)
            next.custom[selected - 7] = v;
        apply(v);
        preferences_store::save_cpu(next);
        config = next;
        ui_status::show(panel, L"Perfil energético aplicado");
    }
}
} // namespace cpu_energy
