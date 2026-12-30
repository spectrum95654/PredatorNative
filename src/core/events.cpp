#include "predator/core/events.hpp"
#include <utility>

namespace predator {
EventDispatcher::EventDispatcher(EventSink sink) : sink_(std::move(sink)) {}

bool EventDispatcher::publish(const Event &e) const {
    if (!sink_)
        return false;
    sink_(e);
    return true;
}
}
