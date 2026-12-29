// Iluminación: envío de cambios al hardware.
#include "app/app.hpp"

namespace app {
void arm_rgb(HWND h) {
    KillTimer(h, RGB_DEBOUNCE);
    if (ui.busy() || ui.close_pending || !ui.edits.pending())
        return;
    auto delay = ui.edits.remaining(GetTickCount64());
    if (!SetTimer(h, RGB_DEBOUNCE, delay ? delay : 1, nullptr))
        throw std::runtime_error("RGB debounce timer failed");
}

void queue_rgb(HWND h, int page, bool brightness_only) {
    if (!ui.ready || ui.updating || ui.close_pending || ui.saved.muted || ui.work == Ui::Work::RGBBatch ||
        page < 0)
        return;
    if (ui.edits.mark(static_cast<unsigned>(page), GetTickCount64())) {
        if (!brightness_only)
            ui.effect_edits |= 1u << page;
        arm_rgb(h);
    }
}

// UI thread snapshots all requested device settings. A one-shot worker owns COM,
// HID; the UI never waits on the hardware mutex during edits.
void flush_rgb(HWND h, bool force) {
    KillTimer(h, RGB_DEBOUNCE);
    if (ui.busy())
        return;
    const auto pending = ui.edits.take(GetTickCount64(), force);
    if (!pending) {
        arm_rgb(h);
        return;
    }
    const auto effect_edits = ui.effect_edits & pending;
    ui.effect_edits &= ~pending;
    std::array<std::optional<rgb::Mode>, 3> desired;
    unsigned submitted = 0;
    for (int page = 0; page < 3; ++page) {
        const unsigned bit = 1u << page;
        if (!(pending & bit))
            continue;
        try {
            auto p = collect_ui(page);
            desired[page] = std::move(p);
            submitted |= bit;
        } catch (...) {
            ui.failed_rgb |= bit;
        }
    }
    if (!submitted) {
        rgb_title(h);
        sync_settings();
        return;
    }
    auto saved = ui.saved;
    ui.work = Ui::Work::RGB;
    timer_display();
    settings_panel::set_available(false);
    try {
        ui.worker = std::thread([saved = std::move(saved), desired = std::move(desired), submitted,
                                 effect_edits, unsaved = ui.rgb_unsaved]() mutable {
            Ui::WorkResult result;
            result.saved = std::move(saved);
            result.rgb_unsaved = unsaved;
            try {
                for (int page = 0; page < 3; ++page) {
                    const unsigned bit = 1u << page;
                    if (!(submitted & bit))
                        continue;
                    try {
                        auto next = result.saved;
                        rgb::remember(next, target_for_page(page), *desired[page], true);
                        OperationLock lock;
                        const bool brightness_only = (effect_edits & bit) == 0;
                        const auto route = rgb::brightness_route(target_for_page(page), brightness_only);
                        if (route.a0 && !route.a4) {
                            next = result.saved;
                            auto active = next.devices[0].active;
                            if (active) {
                                auto remembered = rgb::remembered(next, LedTarget::Keyboard, *active);
                                remembered.brightness = desired[page]->brightness;
                                rgb::remember(next, LedTarget::Keyboard, remembered, true);
                            }
                        }
                        if (route.a4) {
                            auto effect = *desired[page];
                            if (page == 0 && effect.brightness == 0)
                                effect.brightness = 100;
                            set_lights(rgb::reports(target_for_page(page), effect));
                        }
                        if (route.a0)
                            set_keyboard_brightness(desired[page]->brightness, nullptr, route.a4);
                        result.saved = std::move(next);
                        // Persist all applied RGB settings even if the GUI remains open during suspension.
                        result.rgb_unsaved = true;
                        preferences_store::save_lighting(result.saved);
                        result.rgb_unsaved = false;
                        result.succeeded |= bit;
                    } catch (const std::exception &e) {
                        result.failed |= bit;
                        result.rgb_error = e.what();
                    } catch (...) {
                        result.failed |= bit;
                        result.rgb_error = "Error RGB";
                    }
                }
            } catch (...) {
                result.failed |= submitted & ~result.succeeded;
            }
            ui.result = std::move(result);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        ui.failed_rgb |= submitted;
        timer_display();
        settings_panel::set_available(!ui.close_pending);
        rgb_title(h);
        throw;
    }
}

bool rgb_action_ready(HWND h) {
    if (ui.busy() || ui.edits.pending()) {
        ui_status::show(h, L"Operación pendiente");
        return false;
    }
    return true;
}

void start_rgb_batch(HWND h, rgb::Preferences next, std::optional<hotkeys_model::Preferences> hotkeys) {
    if (!rgb_action_ready(h))
        return;
    auto batch = rgb::active_reports(next);
    if (batch.empty() && !hotkeys)
        throw std::invalid_argument("Empty RGB batch");
    auto previous = ui.saved;
    ui.work = Ui::Work::RGBBatch;
    if (hotkeys)
        for (auto c : ui.modules)
            EnableWindow(c, FALSE);
    sync_rgb_actions();
    timer_display();
    settings_panel::set_available(false);
    try {
        ui.worker = std::thread([previous = std::move(previous), next = std::move(next),
                                 batch = std::move(batch), hotkeys]() mutable {
            Ui::WorkResult r;
            r.saved = previous;
            try {
                OperationLock lock;
                try {
                    if (!batch.empty())
                        apply_lights(next);
                    if (hotkeys) {
                        preferences_store::save_all({next, *hotkeys});
                        r.all_saved = true;
                    } else
                        preferences_store::save_lighting(next);
                    r.saved = std::move(next);
                    r.batch_ok = true;
                } catch (const std::exception &e) {
                    r.rgb_error = e.what();
                    try {
                        auto old = rgb::active_reports(previous);
                        if (!batch.empty() && !old.empty())
                            apply_lights(previous);
                    } catch (...) {}
                }
            } catch (...) {}
            ui.result = std::move(r);
        });
    } catch (...) {
        ui.work = Ui::Work::Idle;
        for (auto c : ui.modules)
            EnableWindow(c, TRUE);
        sync_rgb_actions();
        timer_display();
        settings_panel::set_available(true);
        throw;
    }
}

void toggle_rgb_power(HWND h) {
    if (!rgb_action_ready(h))
        return;
    if (!rgb::complete(ui.saved)) {
        ui_status::show(h, L"Configuración RGB incompleta");
        return;
    }

    auto next = ui.saved;
    next.muted = !next.muted;
    start_rgb_batch(h, std::move(next));
}
} // namespace app
