#include "../../cooling_panel.hpp"

namespace cooling_panel {

bool Panel::manual() const {
    return state && predator::cooling::mode(state->behavior) == predator::cooling::Mode::Manual;
}

bool Panel::manual_values() const {
    return manual() && predator::cooling::percent(state->cpu_percent) &&
           predator::cooling::percent(state->gpu_percent);
}

bool Panel::channel_manual(int i) const {
    return manual_values() && (predator::cooling::manual_mask(state->behavior) & (1u << i));
}

void Panel::observe(std::optional<predator::FansState> s, bool force) {
    const bool same =
        (!s && !state) || (s && state && s->behavior == state->behavior &&
                           s->cpu_percent == state->cpu_percent && s->gpu_percent == state->gpu_percent);
    if (same && !force)
        return;
    state = s;
    if (s) {
        if (predator::cooling::percent(s->cpu_percent))
            cpu = s->cpu_percent;
        if (predator::cooling::percent(s->gpu_percent))
            gpu = s->gpu_percent;
    }
    sync();
}

void Panel::accepted(predator::cooling::Request r) {
    remembered = predator::cooling::remember(remembered, r);
}

void Panel::set_rpm(int i, std::optional<uint16_t> rpm) {
    auto text = rpm ? std::to_wstring(*rpm) + L" RPM" : L"— RPM";
    wchar_t old[64]{};
    GetWindowTextW(rpms[i], old, 64);
    if (text != old)
        SetWindowTextW(rpms[i], text.c_str());
}

void Panel::clear_rpms() {
    set_rpm(0, {});
    set_rpm(1, {});
}
} // namespace cooling_panel
