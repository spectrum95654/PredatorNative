#include "runtime_internal.hpp"

namespace predator {

void Runtime::Impl::finish_listener() {
    if (worker.joinable())
        worker.join();
    if (stop) {
        CloseHandle(stop);
        stop = nullptr;
    }
}

void Runtime::Impl::listener_finished() {
    finish_listener();
    if (restart_pending && !stopping && !suspended) {
        restart_pending = false;
        release_monitors();
        start_sources();
    }
}

void Runtime::Impl::start_listener() {
    if (options.profile_button && !worker.joinable() && !stopping && !suspended) {
        try {
            stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (!stop)
                throw std::runtime_error("Profile stop event failed");
            worker = std::thread([this] {
                try {
                    ProfileButtonListener listen;
                    while (listen.wait(INFINITE, stop)) {
                        if (WaitForSingleObject(stop, 0) == WAIT_OBJECT_0)
                            break;
                        try {
                            auto t = cycle_profile(mask.load());
                            if (t)
                                PostMessageW(hwnd, base + 3, static_cast<WPARAM>(t->after), 0);
                            else
                                PostMessageW(hwnd, base + 4, 1, 0);
                        } catch (...) {
                            PostMessageW(hwnd, base + 4, 2, 0);
                        }
                    }
                } catch (...) {
                    PostMessageW(hwnd, base + 4, 3, 0);
                }
            });
        } catch (...) {
            if (stop) {
                CloseHandle(stop);
                stop = nullptr;
            }
            report("Profile HID registration failed");
        }
    }
}

void Runtime::Impl::recover_listener() {
    if (stopping || suspended || restart_pending)
        return;
    if (worker.joinable() && WaitForSingleObject(worker.native_handle(), 0) == WAIT_OBJECT_0)
        finish_listener();
    start_listener();
}
}
