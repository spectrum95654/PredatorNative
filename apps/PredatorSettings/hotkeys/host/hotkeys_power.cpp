#include "host_internal.hpp"

namespace hotkeys_host {
namespace detail {

// Later events coalesce and never shorten a pending settling wait.
void Host::schedule_auto(UINT delay) {
    if (!closing && !suspended) {
        const auto now = GetTickCount64();
        const auto due = now + delay;
        if (!auto_pending || due > auto_due)
            auto_due = due;
        auto_pending = true;
        SetTimer(window, auto_profile_timer,
                 auto_due > now ? static_cast<UINT>(auto_due - now) : 1, nullptr);
    }
}

void Host::automatic() {
    KillTimer(window, auto_profile_timer);
    if (closing || suspended || !auto_pending || direct.joinable())
        return;
    auto_pending = false;
    auto_query = true;
    menu_query = false;
    direct_result = 254;
    auto_source.reset();
    auto_profile.reset();
    const auto threshold = prefs.eco_threshold;
    try {
        const auto on_ac = prefs.ac_profile, on_battery = prefs.battery_profile;
        direct = std::thread([this, threshold, on_ac, on_battery] {
            try {
                const auto status = predator::profile_status();
                const int ac = status.source == predator::PowerSource::AC;
                const unsigned wanted = ac ? on_ac : on_battery;
                // The first check (-1) also applies it, so it holds after a restart.
                if (last_on_ac != ac && wanted) {
                    const auto target = hotkeys_model::from_tile(wanted - 1);
                    if (predator::profile_available(target, status.source) && predator::set_profile(target))
                        direct_result = static_cast<unsigned>(target);
                }
                last_on_ac = ac;
                auto change = predator::apply_automatic_profile(threshold, &auto_source, &auto_profile);
                if (change)
                    direct_result = static_cast<unsigned>(change->after);
            } catch (...) {
                direct_result = 255;
            }
        });
    } catch (...) {
        auto_query = false;
        charger_known();
    }
}

void Host::reload() {
    const auto old = prefs.eco_threshold;
    prefs = load();
    if (runtime)
        runtime->profile_mask(prefs.profiles);
    sync_icon();
    overclock.enable(prefs.turbo_oc);
    if (old != prefs.eco_threshold)
        schedule_auto();
}

void Host::cancel_resume_rgb() noexcept {
    KillTimer(window, resume_rgb_timer);
    resume_rgb_pending = false;
    resume_rgb_armed = false;
    resume_rgb_due = 0;
}

void Host::arm_resume_rgb(UINT delay) noexcept {
    if (!closing && !session_locked && resume_rgb_pending && !resume_rgb_armed) {
        resume_rgb_armed = SetTimer(window, resume_rgb_timer, delay, nullptr) != 0;
        resume_rgb_due = resume_rgb_armed ? GetTickCount64() + delay : 0;
    }
}

// Resume without a locked session uses the existing settling delay. When locked,
// the unlock event is authoritative; cancel stale timers and coalesce events.
// Windows reports the current value on registration: only real changes show the OSD.
// Unplug needs no EC; on plug the automatic profile's single query also feeds the OSD.
void Host::power_condition_changed(DWORD value) {
    const bool changed = power_condition && *power_condition != value;
    power_condition = value;
    if (!changed || closing || suspended)
        return;
    KillTimer(window, battery_osd_timer);
    battery_pending = true;
    if (value != 0)
        SetTimer(window, battery_osd_timer, unplug_osd_ms, nullptr);
    schedule_auto(value == 0 ? charger_settle_ms : auto_delay_ms);
}

void Host::show_unplugged() {
    KillTimer(window, battery_osd_timer);
    if (battery_pending && power_condition && *power_condition != 0)
        show_battery(battery_osd::Source::Battery);
}

void Host::charger_known() {
    if (!battery_pending || !power_condition || *power_condition != 0)
        return;
    auto source = battery_osd::Source::Plugged;
    if (auto_source == predator::PowerSource::AC)
        source = battery_osd::Source::Charger;
    else if (auto_source == predator::PowerSource::UsbPd)
        source = battery_osd::Source::UsbPd;
    show_battery(source);
}

// Fn+F10 reports "enabled" but Windows still has the touchpad off (turned off from
// the app, mouse removed): turn Windows back on. Event driven, no polling.
void Host::recover_touchpad() {
    const auto now = GetTickCount64();
    if (now < touch_recover_until)
        return;
    if (predator::windows_touchpad_enabled() == std::optional<bool>(false) &&
        predator::send_windows_touchpad_toggle()) {
        touch_recover_until = now + 1000;
        SetTimer(window, touch_refresh_timer, 400, nullptr);
    }
}

void Host::show_battery(battery_osd::Source source) {
    battery_pending = false;
    SYSTEM_POWER_STATUS status{};
    if (!closing && !suspended && !session_locked && GetSystemPowerStatus(&status) &&
        status.BatteryLifePercent <= 100) {
        apply_system_theme();
        if (indicator.show_battery_source(window, status.BatteryLifePercent,
                                          source != battery_osd::Source::Battery, battery_osd::name(source),
                                          battery_osd::duration_ms))
            battery_osd_until = GetTickCount64() + battery_osd::duration_ms;
    }
    if (deferred_osd) {
        const auto now = GetTickCount64();
        const UINT delay = battery_osd_until > now ? static_cast<UINT>(battery_osd_until - now) : 1;
        SetTimer(window, deferred_osd_timer, delay, nullptr);
    }
}

// The automatic profile change follows the charger: queue it behind the battery OSD.
void Host::show_after_battery(predator::OsdState state) {
    const auto now = GetTickCount64();
    if (!battery_pending && now >= battery_osd_until) {
        show(state);
        return;
    }
    deferred_osd = state;
    if (!battery_pending)
        SetTimer(window, deferred_osd_timer, static_cast<UINT>(battery_osd_until - now), nullptr);
}

void Host::show_deferred() {
    KillTimer(window, deferred_osd_timer);
    if (deferred_osd && !closing && !session_locked)
        show(*deferred_osd);
    deferred_osd.reset();
}

void Host::cancel_battery_osd() noexcept {
    KillTimer(window, battery_osd_timer);
    KillTimer(window, deferred_osd_timer);
    battery_pending = false;
    deferred_osd.reset();
}

void Host::power_event(WPARAM w, LPARAM l) {
    if (w == PBT_APMSUSPEND) {
        suspended = true;
        auto_pending = false;
        KillTimer(window, auto_profile_timer);
        cancel_battery_osd();
        cancel_resume_rgb();
        resume_seen = false;
        return;
    }
    if ((w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND) && !resume_seen) {
        suspended = false;
        resume_seen = true;
        resume_rgb_pending = true;
        arm_resume_rgb();
        schedule_auto(3000);
        // Térmico es un control por software: se relanza si "Inicio auto" está activo.
        if (thermal_runtime::auto_start())
            thermal_runtime::launch();
        return;
    }
    bool changed = w == PBT_APMPOWERSTATUSCHANGE;
    if (w == PBT_POWERSETTINGCHANGE && l) {
        const auto *data = reinterpret_cast<const POWERBROADCAST_SETTING *>(l);
        changed = IsEqualGUID(data->PowerSetting, acdc_source) ||
                  IsEqualGUID(data->PowerSetting, battery_percent);
        if (IsEqualGUID(data->PowerSetting, acdc_source) && data->DataLength >= sizeof(DWORD)) {
            DWORD value = 0;
            std::memcpy(&value, data->Data, sizeof(value));
            power_condition_changed(value);
        }
    }
    if (changed) {
        if (resume_rgb_pending)
            arm_resume_rgb();
        schedule_auto();
    }
}

void Host::session_changed(predator::SessionChange s) {
    if (s == predator::SessionChange::Suspend || s == predator::SessionChange::Lock)
        hide();
    if (s == predator::SessionChange::Lock) {
        session_locked = true;
        KillTimer(window, resume_rgb_timer);
        resume_rgb_armed = false;
    }
    if (s == predator::SessionChange::Unlock) {
        session_locked = false;
        KillTimer(window, resume_rgb_timer);
        resume_rgb_armed = false;
        resume_rgb_pending = true;
        arm_resume_rgb(unlock_rgb_delay_ms);
    }
    if (s == predator::SessionChange::Logoff) {
        cancel_resume_rgb();
    }
}

void Host::restore_after_resume() {
    if (!resume_rgb_armed || GetTickCount64() < resume_rgb_due)
        return;
    KillTimer(window, resume_rgb_timer);
    resume_rgb_armed = false;
    if (closing || session_locked || !resume_rgb_pending)
        return;
    try {
        if (launch(L"--restore-unlock"))
            resume_rgb_pending = false;
    } catch (...) {}
}
}
}
