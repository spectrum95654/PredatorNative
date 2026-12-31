#include "modes_apply.hpp"
#include "controls/panel/controls_panel.hpp"
#include "cooling/thermal/thermal_panel.hpp"
#include "cooling/thermal/thermal_runtime.hpp"
#include "cpu/cpu_energy.hpp"
#include "predator/core/platform.hpp"
#include "predator/power/fans.hpp"
#include <algorithm>

namespace modes {
namespace {
bool apply_profile(unsigned value) {
    const auto status = predator::profile_status();
    const auto target = hotkeys_model::from_tile(value - 1);
    if (status.current == target)
        return true;
    predator::OperationLock lock;
    return predator::profile_available(target, status.source) && predator::set_profile(target);
}

bool apply_cooling(unsigned value) {
    if (value == 4)
        return thermal_panel::active() || thermal_runtime::launch();
    if (thermal_panel::active()) {
        if (!thermal_runtime::stop())
            return false;
        // Espera acotada a que Térmico suelte los ventiladores.
        for (int i = 0; i < 50 && thermal_panel::active(); ++i)
            Sleep(100);
        if (thermal_panel::active())
            return false;
    }
    const auto saved = preferences_store::load().cooling;
    predator::OperationLock lock;
    const auto fans = predator::read_fans();
    predator::configure_fans(fans.behavior, value == 3 ? saved.mask : 0, value == 2, saved.cpu, saved.gpu, -1);
    return true;
}

bool apply_cpu(unsigned value) {
    const unsigned plan = value - 1;
    auto settings = preferences_store::load().cpu;
    const auto values = plan == 0  ? cpu_energy::read(cpu_energy::active(), true)
                        : plan < 7 ? cpu_presets::presets[plan]
                                   : settings.custom[plan - 7];
    cpu_energy::apply(values);
    settings.selected = plan;
    preferences_store::save_cpu(settings);
    return true;
}

bool apply_rate(unsigned value) {
    const auto display = controls_panel::Panel::read_display();
    if (display.rates.empty())
        return false;
    const unsigned hz = value == modes_model::hz_max ? display.rates.back() : value;
    if (std::find(display.rates.begin(), display.rates.end(), hz) == display.rates.end())
        return false;
    if (hz == display.current && !display.drr.enabled)
        return true;
    return controls_panel::Panel::change_rate(display.name, display.drr.enabled, hz);
}
} // namespace

unsigned apply(const modes_model::Mode &mode) noexcept {
    unsigned failed = 0;
    bool (*const steps[])(unsigned) = {apply_profile, apply_cooling, apply_cpu, nullptr, apply_rate};
    for (unsigned f = 0; f < modes_model::fields; ++f) {
        if (!mode[f] || !steps[f])
            continue;
        bool ok = false;
        try {
            ok = steps[f](mode[f]);
        } catch (...) {}
        if (!ok)
            failed |= 1u << f;
    }
    return failed;
}

std::wstring failure_text(unsigned failed) {
    constexpr const wchar_t *names[] = {L"perfil", L"refrigeración", L"Energía CPU", L"iluminación",
                                        L"frecuencia"};
    std::wstring text;
    for (unsigned f = 0; f < modes_model::fields; ++f)
        if (failed & (1u << f))
            text += (text.empty() ? L"No se pudo cambiar: " : L", ") + std::wstring(names[f]);
    return text;
}
} // namespace modes
