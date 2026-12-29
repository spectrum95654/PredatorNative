#include "../../cooling_panel.hpp"

namespace cooling_panel {

std::optional<predator::cooling::Request> Panel::request_mode() {
    if (updating || blocked || !shown || thermal_view)
        return {};
    int i = selected_mode();
    if (i < 0 || i > 2)
        return {};
    auto m = static_cast<predator::cooling::Mode>(i);
    if ((!state || !predator::cooling::recognized(state->behavior)) &&
        m != predator::cooling::Mode::Auto) {
        sync();
        return {};
    }
    if (state && predator::cooling::mode(state->behavior) == m) {
        sync();
        return {};
    }
    return request_for(m, state && predator::cooling::recognized(state->behavior)
                              ? static_cast<unsigned>(state->behavior)
                              : 0u);
}

predator::cooling::Request Panel::request_for(predator::cooling::Mode m, unsigned expected) const {
    return {m, remembered.cpu, remembered.gpu, -1, remembered.mask, expected};
}

std::optional<predator::cooling::Request> Panel::request_auto(int i) {
    if (updating || blocked || !shown || !manual_values() || i < 0 || i > 1)
        return {};
    auto mask = predator::cooling::manual_mask(state->behavior) ^ (1u << i);
    return predator::cooling::Request{
        mask ? predator::cooling::Mode::Manual : predator::cooling::Mode::Auto,
        (mask & 1) && !(predator::cooling::manual_mask(state->behavior) & 1) ? remembered.cpu : cpu,
        (mask & 2) && !(predator::cooling::manual_mask(state->behavior) & 2) ? remembered.gpu : gpu,
        -1,
        mask,
        state->behavior};
}

int Panel::index(HWND h) const {
    if (!h)
        return -1;
    for (int i = 0; i < 2; ++i)
        if (h == edits[i])
            return i;
    return -1;
}

std::optional<predator::cooling::Request> Panel::request_speed(HWND h, bool edit, bool commit) {
    if (updating || blocked || !shown || !manual_values())
        return {};
    int i = -1;
    for (int j = 0; j < 2; ++j)
        if (h == (edit ? edits[j] : sliders[j]))
            i = j;
    if (i < 0 || !channel_manual(i))
        return {};
    unsigned v = 0;
    auto old = i ? gpu : cpu;
    if (edit) {
        wchar_t str[8]{};
        GetWindowTextW(h, str, 8);
        if (!*str) {
            sync();
            return {};
        }
        for (auto c = str; *c; ++c) {
            if (*c < L'0' || *c > L'9') {
                sync();
                return {};
            }
            v = v * 10 + (*c - L'0');
        }
    } else
        v = static_cast<unsigned>(SendMessageW(h, TBM_GETPOS, 0, 0));
    if (!predator::cooling::percent(v)) {
        sync();
        return {};
    }
    if (!commit) {
        SetWindowTextW(edits[i], std::to_wstring(v).c_str());
        return {};
    }
    if (v == old)
        return {};
    return predator::cooling::Request{predator::cooling::Mode::Manual,
                                      i ? cpu : v,
                                      i ? v : gpu,
                                      i,
                                      predator::cooling::manual_mask(state->behavior),
                                      state->behavior};
}
} // namespace cooling_panel
