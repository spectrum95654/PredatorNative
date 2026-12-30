#pragma once
#include "predator/protocol/protocol.hpp"
#include <functional>
#include <variant>

namespace predator {
struct CapsChanged {
    bool enabled;
};

struct NumChanged {
    bool enabled;
};

struct MicChanged {
    bool muted;
};

struct TouchpadChanged {
    bool enabled;
}; // only confirmed physical state

struct ProfileChanged {
    Profile profile;
};

struct PredatorRequested {};
enum class SessionChange { Lock, Unlock, Suspend, Resume, Logon, Logoff, PowerChanged };

struct SessionChanged {
    SessionChange change;
};

using Event = std::variant<CapsChanged, NumChanged, MicChanged, TouchpadChanged, ProfileChanged,
                           PredatorRequested, SessionChanged>;
using EventSink = std::function<void(const Event &)>;

// Synchronous dispatcher on host thread. No polling, queue, or worker.
class EventDispatcher {
    EventSink sink_;

public:
    explicit EventDispatcher(EventSink sink = {});
    bool publish(const Event &) const;
};
}
