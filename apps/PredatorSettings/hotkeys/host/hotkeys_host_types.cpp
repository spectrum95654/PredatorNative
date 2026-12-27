#include "host_internal.hpp"

namespace hotkeys_host {
namespace detail {

Handle::~Handle() {
    if (h)
        CloseHandle(h);
}

std::optional<bool> Host::physical_touch() const noexcept {
    return runtime ? runtime->touchpad_state() : std::nullopt;
}

std::optional<bool> Host::effective_touch() const noexcept {
    return predator::effective_touchpad(predator::windows_touchpad_enabled(), physical_touch());
}

unsigned Host::touch_code(std::optional<bool> state) noexcept {
    return state ? (*state ? 2 : 1) : 0;
}

void Host::activate() {
    open_settings();
}

void Host::hide() noexcept {
    indicator.close();
}
}
}
