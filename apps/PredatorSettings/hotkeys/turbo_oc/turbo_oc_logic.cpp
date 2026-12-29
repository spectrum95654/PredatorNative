#include "turbo_oc_logic.hpp"

namespace turbo_oc {
Result Controller::update(bool enabled, std::optional<bool> turbo, const Gpu &gpu) {
    if (!checked) {
        if (!enabled)
            checked = true; // apagado al arrancar: no se lee
        else if (!turbo)
            return Result::Done; // todavía no se conoce el perfil
        else if (const auto now = gpu.read()) {
            checked = true;
            if (*now == boost)
                state = State::On; // quedó puesto en una sesión anterior
        }
    }
    if (enabled && !turbo)
        return Result::Done;
    const bool want = enabled && *turbo;
    if (state == (want ? State::On : State::Off))
        return Result::Done;

    const auto target = want ? boost : stock;
    for (unsigned i = 0; i < attempts; ++i) {
        state = State::Unsure;
        if (gpu.write(target) && gpu.read() == target) {
            state = want ? State::On : State::Off;
            return Result::Done;
        }
        // Al subir, volver a 0/0 antes de reintentar o desistir.
        if (want && gpu.write(stock))
            state = State::Off;
        if (i + 1 < attempts && !gpu.pause())
            return Result::Cancelled;
    }
    return want ? Result::ApplyFailed : Result::RemoveFailed;
}

void Controller::release(const Gpu &gpu) {
    if (state != State::Off && gpu.write(stock))
        state = State::Off;
}
} // namespace turbo_oc
