#include "../../../cpu_energy.hpp"

namespace cpu_energy {

bool Panel::custom() const noexcept {
    return selected == 7 || selected == 8;
}

Values Panel::displayed() const {
    if (selected == cpu_presets::current_plan)
        return current;
    if (selected == 0)
        return defaults;
    if (selected < 7)
        return cpu_presets::presets[selected];
    const auto slot = selected - 7;
    return drafts[slot] ? *drafts[slot] : config.custom[slot];
}

bool Panel::editable(unsigned i) const noexcept {
    return ready && custom() && !cpu_presets::dynamic(i);
}

bool Panel::unapplied(unsigned slot) const noexcept {
    return drafts[slot] && !cpu_presets::matches(*drafts[slot], config.custom[slot]);
}

// Keeps what is on screen, even when the limits are still inconsistent.
void Panel::capture() {
    if (!ready || !custom())
        return;
    auto v = displayed();
    for (unsigned i = 0; i < 26; ++i) {
        if (cpu_presets::dynamic(i))
            continue;
        if (i < 20) {
            wchar_t b[16]{};
            GetWindowTextW(fields[i], b, 16);
            if (auto p = cpu_power_model::percent_text(b))
                v[i] = *p;
        } else if (auto n = SendMessageW(fields[i], CB_GETCURSEL, 0, 0); n >= 0)
            v[i] = static_cast<unsigned>(n);
    }
    drafts[selected - 7] = v;
}

void Panel::populate() {
    populating = true;
    auto v = displayed();
    const bool blank = selected == 0 && !defaults_valid;
    for (unsigned i = 0; i < 26; ++i) {
        const bool enabled = editable(i);
        if (!cpu_presets::dynamic(i)) {
            if (i < 20)
                SetWindowTextW(fields[i], blank ? L"" : std::to_wstring(v[i]).c_str());
            else
                SendMessageW(fields[i], CB_SETCURSEL, blank ? static_cast<WPARAM>(-1) : v[i], 0);
        }
        gdi_engine::set_native_enabled(fields[i], enabled);
        gdi_engine::set_native_visible(fields[i], enabled);
        if (i < 20) {
            gdi_engine::set_native_enabled(spins[i], enabled);
            gdi_engine::set_native_visible(spins[i], enabled);
        }
        InvalidateRect(panel, &field_bounds[i], TRUE);
    }
    populating = false;
    const bool edit = ready && custom();
    gdi_engine::set_native_enabled(reset, edit && defaults_valid);
    gdi_engine::set_native_enabled(copy_button, edit);
    gdi_engine::set_native_enabled(apply_button, ready && selected != cpu_presets::current_plan &&
                                                     (selected != 0 || defaults_valid));
    validate();
}

Values Panel::collect() {
    if (!custom())
        return displayed();
    capture();
    auto v = displayed();
    if (!field_error().empty() || !cpu_presets::valid(v))
        throw std::runtime_error("CPU limits");
    return v;
}

void Panel::command(int code, int notification) {
    if (code == 0) {
        if (!populating && (notification == EN_CHANGE || notification == CBN_SELCHANGE)) {
            capture();
            validate();
            refresh_names();
        }
    } else if (code == 1 && notification == CBN_SELCHANGE) {
        capture();
        auto n = SendMessageW(combo, CB_GETCURSEL, 0, 0);
        if (n >= 0)
            selected = static_cast<unsigned>(n);
        populate();
    } else if (code == 2 && notification == BN_CLICKED && custom() && defaults_valid) {
        drafts[selected - 7] = defaults;
        populate();
        refresh_names();
    } else if (code == 4 && notification == BN_CLICKED && ready && custom()) {
        copy_from();
    } else if (code == 3 && notification == BN_CLICKED && ready &&
               selected != cpu_presets::current_plan) {
        const auto error = custom() ? field_error() : std::wstring{};
        if (!error.empty()) {
            validate();
            ui_status::show(panel, error.c_str());
            return;
        }
        auto v = collect();
        auto next = config;
        next.selected = selected;
        if (custom())
            next.custom[selected - 7] = v;
        apply(v);
        current = v;
        current_valid = true;
        preferences_store::save_cpu(next);
        config = next;
        if (custom())
            drafts[selected - 7].reset();
        refresh_names();
        ui_status::show(panel, L"Perfil energético aplicado");
    }
}
} // namespace cpu_energy
