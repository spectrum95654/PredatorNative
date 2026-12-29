#pragma once
#include "predator/core/runtime.hpp"
#include "predator/lighting/keyboard.hpp"
#include "predator/input/buttons.hpp"
#include "predator/devices/audio.hpp"
#include "predator/input/touchpad.hpp"
#include "predator/core/session.hpp"
#include "predator/power/profiles.hpp"
#include "predator/core/platform.hpp"
#include <dbt.h>
extern "C" {
#include <hidsdi.h>
}
#include <thread>
#include <atomic>
#include <stdexcept>
#include <utility>

namespace predator {
struct Runtime::Impl {
    HWND hwnd;
    UINT base;
    Controller controller;
    std::function<void(const char *)> error;
    LockKeyState locks;
    TouchpadState touch;
    std::unique_ptr<RawLockKeyMonitor> raw;
    std::unique_ptr<MicDeviceMonitor> device;
    std::unique_ptr<MicMuteMonitor> mic;
    // Last mute state the user left; a newly connected microphone inherits it.
    std::optional<bool> mic_muted;
    std::unique_ptr<TouchpadMonitor> pad;
    std::unique_ptr<SessionMonitor> session;
    HDEVNOTIFY hid_notify = nullptr;
    HANDLE stop = nullptr;
    std::thread worker;
    RuntimeOptions options{};
    std::atomic<unsigned> mask{all_profiles_mask};
    bool suspended = false, restart_pending = false, stopping = false, resume_seen = false;

    Impl(HWND h, UINT b, ControllerCallbacks cb, Preferences p, std::function<void(const char *)> err);

    ~Impl();

    void release_monitors();

    void request_stop();

    void finish_listener();

    void stop_sources();

    void begin_stop();

    void listener_finished();

    void report(const char *s);

    void emit(const Event &e);

    void start_sources();

    void start_listener();

    void start(RuntimeOptions o);

    void recover_listener();

    void session_changed(SessionChange change);

    bool process(UINT m, WPARAM w, LPARAM l);
};
}
