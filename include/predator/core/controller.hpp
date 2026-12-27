#pragma once
#include "predator/core/events.hpp"
#include "predator/protocol/osd_protocol.hpp"
#include "predator/core/config.hpp"

namespace predator {
struct ControllerCallbacks {
    std::function<void(OsdState)> show_osd;
    std::function<void()> activate;
    std::function<void(SessionChange)> session;
};

// Call from host event loop with confirmed states. Never writes hardware.
class Controller {
    Preferences prefs_;
    ControllerCallbacks callbacks_;

public:
    explicit Controller(Preferences = {}, ControllerCallbacks = {});

    void preferences(Preferences p) noexcept {
        prefs_ = p;
    }

    bool handle(const Event &) const;
};
}
