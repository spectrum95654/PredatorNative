#include "runtime_internal.hpp"

namespace predator {

Runtime::Impl::Impl(HWND h, UINT b, ControllerCallbacks cb, Preferences p, std::function<void(const char *)> err) : hwnd(h), base(b), controller(p, std::move(cb)), error(std::move(err)) {}

Runtime::Impl::~Impl() {
    if (hid_notify)
        UnregisterDeviceNotification(hid_notify);
    stop_sources();
}

void Runtime::Impl::release_monitors() {
    pad.reset();
    mic.reset();
    device.reset();
    raw.reset();
    MSG msg{};
    while (PeekMessageW(&msg, hwnd, base, base + 5, PM_REMOVE)) {};
}

void Runtime::Impl::request_stop() {
    if (stop)
        SetEvent(stop);
    release_monitors();
}

void Runtime::Impl::stop_sources() {
    request_stop();
    finish_listener();
}

void Runtime::Impl::begin_stop() {
    stopping = true;
    restart_pending = false;
    session.reset();
    request_stop();
}

void Runtime::Impl::report(const char *s) {
    if (error)
        error(s);
}

void Runtime::Impl::emit(const Event &e) {
    controller.handle(e);
}

void Runtime::Impl::start_sources() {
    auto o = options;
    if (o.raw_keyboard)
        try {
            raw = std::make_unique<RawLockKeyMonitor>(hwnd);
            locks.confirm(lock_keys_for_current_thread(), {});
        } catch (...) {
            report("Raw Input registration failed");
        }
    if (o.microphone) {
        try {
            device = std::make_unique<MicDeviceMonitor>(hwnd, base + 1);
        } catch (...) {
            report("Microphone device subscription failed");
        }
        try {
            mic = std::make_unique<MicMuteMonitor>(hwnd, base);
        } catch (...) {
            report("Microphone endpoint unavailable");
        }
        if (!mic_muted)
            try {
                mic_muted = default_microphone_muted();
            } catch (...) {}
    }
    if (o.touchpad)
        try {
            pad = std::make_unique<TouchpadMonitor>(hwnd, base + 2);
        } catch (...) {
            report("Touchpad WMI subscription failed");
        }
    start_listener();
}

void Runtime::Impl::start(RuntimeOptions o) {
    options = o;
    mask.store(o.profile_mask);
    if (o.session)
        session = std::make_unique<SessionMonitor>(hwnd);
    if (o.profile_button) {
        DEV_BROADCAST_DEVICEINTERFACE_W filter{};
        filter.dbcc_size = sizeof(filter);
        filter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        HidD_GetHidGuid(&filter.dbcc_classguid);
        hid_notify = RegisterDeviceNotificationW(hwnd, &filter, DEVICE_NOTIFY_WINDOW_HANDLE);
    }
    start_sources();
}

Runtime::Runtime(HWND h, UINT b, ControllerCallbacks cb, Preferences p, RuntimeOptions o,
                 std::function<void(const char *)> err) {
    if (!IsWindow(h) || b < WM_APP || b > 0xbffa)
        throw std::invalid_argument("Invalid runtime window or message range");
    impl_ = std::make_unique<Impl>(h, b, std::move(cb), p, std::move(err));
    impl_->start(o);
}

Runtime::~Runtime() = default;

bool Runtime::process(UINT m, WPARAM w, LPARAM l) {
    return impl_->process(m, w, l);
}

std::optional<bool> Runtime::touchpad_state() const noexcept {
    return impl_->touch.state();
}

HANDLE Runtime::worker_handle() noexcept {
    return impl_->worker.joinable() ? impl_->worker.native_handle() : nullptr;
}

void Runtime::worker_finished() {
    if (impl_->worker.joinable() && WaitForSingleObject(impl_->worker.native_handle(), 0) == WAIT_OBJECT_0)
        impl_->listener_finished();
}

void Runtime::begin_stop() {
    impl_->begin_stop();
}

void Runtime::preferences(Preferences p) {
    impl_->controller.preferences(p);
}

void Runtime::profile_mask(unsigned mask) noexcept {
    if (valid_profile_mask(mask))
        impl_->mask.store(mask);
}
}
