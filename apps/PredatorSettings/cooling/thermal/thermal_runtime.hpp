#pragma once
// Active only on demand. No mandatory Hotkeys dependency or periodic mode reads.
#include <windows.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include "thermal_model.hpp"
#include "preferences/preferences_store.hpp"
#include "../../../common/ipc_names.hpp"
#include "predator/wmi/acer.hpp"
#include "predator/core/platform.hpp"
#include "predator/protocol/config_protocol.hpp"

namespace thermal_runtime {
inline constexpr auto &stop_name = predator_ipc::thermal_stop;
inline constexpr wchar_t window_name[] = L"PredatorNative.Thermal.Worker";
inline constexpr wchar_t status_name[] = L"PredatorNative.Thermal.Status";

WPARAM current_status() noexcept;

// Las dos elecciones viven en settings.ini: «Térmico elegido» y «Sincronizar ventiladores».
inline void set_flag(bool preferences_model::Settings::*flag, bool on) noexcept {
    try {
        preferences_store::save_thermal_flag(flag, on);
    } catch (...) {}
}
inline bool flag(bool preferences_model::Settings::*value) noexcept {
    try {
        return preferences_store::load().*value;
    } catch (...) {
        return false;
    }
}
inline void remember(bool on) noexcept {
    set_flag(&preferences_model::Settings::thermal_at_logon, on);
}
inline void set_synced(bool on) noexcept {
    set_flag(&preferences_model::Settings::thermal_sync, on);
}
inline bool synced() noexcept {
    return flag(&preferences_model::Settings::thermal_sync);
}
// Antes de lanzar Térmico al iniciar sesión: si fallara, la EC queda regulando sola.
void auto_before_launch() noexcept;
inline bool remembered() noexcept {
    return flag(&preferences_model::Settings::thermal_at_logon);
}

struct Handle {
    HANDLE h{};

    ~Handle();

    Handle() = default;
    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;

    void reset(HANDLE next = nullptr) noexcept;
};

void notify(WPARAM status = 0) noexcept;

bool stop() noexcept;


bool launch();

uint64_t call(const wchar_t *m, uint64_t v, bool write = false);

// Forces a fresh connection for the next thermal operation.
void reconnect() noexcept;

inline constexpr wchar_t telemetry_name[] = L"PredatorNative.Thermal.Telemetry";
inline constexpr wchar_t timestamp_name[] = L"PredatorNative.Thermal.Timestamp";
inline constexpr wchar_t view_name[] = L"PredatorNative.Thermal.View";
inline constexpr unsigned channel_message = WM_APP + 131, view_message = WM_APP + 132,
                          reload_message = WM_APP + 133;

bool set_channels(unsigned mask) noexcept;

// Asks the running worker to read the saved profile again.
bool reload_settings() noexcept;

void request_view() noexcept;

bool view_visible() noexcept;

thermal_model::Telemetry current_telemetry(uint64_t *stamp = nullptr) noexcept;

unsigned temperature(unsigned selector);

unsigned optional_temperature(unsigned selector) noexcept;

class Controller {
    thermal_model::Control cpu, gpu;
    std::optional<unsigned> sent_cpu, sent_gpu;
    bool ready = false; // ya hubo lectura de CPU y de GPU (o la de CPU en su lugar)
    uint64_t next_curve = 0, interval;
    unsigned target, mask = 0;
    bool waiting = false, mode_known = false;

    static predator::ManualFan fan(unsigned channels);

    unsigned behavior();

    void write(predator::ManualFan channel, unsigned v, std::optional<unsigned> &sent);

    void request_auto();

    void clear();

public:
    thermal_model::Telemetry telemetry{};

    explicit Controller(const thermal_model::Profile &p);

    bool idle() const noexcept;

    void channels(unsigned value) noexcept;

    // New curves and timings without releasing the fans.
    void apply(const thermal_model::Profile &p);

    // 0 running, 4 no selected sensor, 6 partial, 7 both AUTO.
    WPARAM sample(bool visible);

    void transient_failure() noexcept;

    // Tras suspender: conexión nueva, espera lecturas y vuelve a escribir todo.
    void resume() noexcept;

    // Devuelve los ventiladores a AUTO.
    void release() noexcept;
};

struct Receiver {
    HANDLE event{};
    Controller *control{};
    bool wake = false, resumed = false;
};

LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);

bool wait_until(Receiver &receiver, DWORD delay);

int run(HINSTANCE inst);
}
