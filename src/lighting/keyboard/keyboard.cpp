#include "predator/lighting/keyboard.hpp"
#include "predator/input/hid.hpp"
#include "predator/core/platform.hpp"
#include <stdexcept>
#include <string>
#include <ostream>

namespace predator {
namespace {
void note(std::ostream *trace, const std::string &s) {
    if (trace)
        *trace << s << '\n';
}

void frame(std::ostream *trace, const char *prefix, const Report &r) {
    if (!trace)
        return;
    constexpr char hex[] = "0123456789ABCDEF";
    *trace << prefix;
    for (auto b : r)
        *trace << ' ' << hex[b >> 4] << hex[b & 15];
    *trace << '\n';
}

// Send the query once. If the reply is stale, retry only GetFeature.
// The original validated script waits 20 ms between the exchange stages.
template <class Decode>
auto request(HidCollection &h, Report tx, const char *stage, std::ostream *trace, Decode decode) {
    note(trace, stage);
    frame(trace, "TX", tx);
    h.send_feature(tx);
    note(trace, "SetFeature: OK");
    constexpr DWORD delays[] = {20, 40, 60};
    for (unsigned i = 0; i < sizeof(delays) / sizeof(delays[0]); ++i) {
        Sleep(delays[i]);
        try {
            auto rx = h.receive_feature();
            frame(trace, "RX", rx);
            return decode(rx);
        } catch (const std::runtime_error &e) {
            note(trace, e.what());
            if (i + 1 == sizeof(delays) / sizeof(delays[0]))
                throw std::runtime_error(std::string(stage) + ": " + e.what());
        }
    }
    throw std::runtime_error(std::string(stage) + ": no valid response");
}

void init_keyboard(HidCollection &h, std::ostream *trace) {
    request(h, keyboard_init(), "Timer init", trace, [](const Report &r) {
        validate_keyboard_init(r);
        return true;
    });
    Sleep(20);
}

KeyboardState read_timer(HidCollection &h, std::ostream *trace) {
    return request(h, keyboard_read(), "Timer read", trace, decode_keyboard);
}

void validate_timer_state(const KeyboardState &s) {
    if (s.state != 1 || s.brightness > 100 || (s.timeout != 0 && s.timeout != 30))
        throw std::runtime_error("Unexpected timer state; state=" + std::to_string(s.state) +
                                 ", brightness=" + std::to_string(s.brightness) +
                                 ", timeout=" + std::to_string(s.timeout));
}
}

KeyboardState read_keyboard(std::ostream *trace) {
    OperationLock l;
    note(trace, "Open COL01");
    HidCollection h;
    init_keyboard(h, trace);
    auto s = read_timer(h, trace);
    validate_timer_state(s);
    note(trace, "Read verified: timeout=" + std::to_string(s.timeout));
    return s;
}

void set_keyboard_timer(bool enabled, std::ostream *trace) {
    const unsigned t = enabled ? 30u : 0u;
    OperationLock l;
    note(trace, "Open COL01");
    HidCollection h;
    init_keyboard(h, trace);
    auto old = read_timer(h, trace);
    validate_timer_state(old);
    note(trace,
         "Before: brightness=" + std::to_string(old.brightness) + ", timeout=" + std::to_string(old.timeout));
    if (old.timeout == t) {
        note(trace, "Already configured; no write needed");
        return;
    }
    std::string ack;
    try {
        (void)request(h, keyboard_write(old.brightness, t), "Timer WRITE", trace, [](const Report &r) {
            validate_keyboard_write_ack(r);
            return true;
        });
    } catch (const std::runtime_error &e) {
        ack = e.what();
        note(trace, "Write stage error: " + ack);
    }
    note(trace, "Write response received or uncertain; explicit readback required");
    Sleep(20);
    try {
        auto now = read_timer(h, trace);
        if (now.state != 1 || now.timeout != t)
            throw std::runtime_error("Readback mismatch: brightness=" + std::to_string(now.brightness) +
                                     ", timeout=" + std::to_string(now.timeout));
        note(trace, "READBACK VERIFIED: timeout=" + std::to_string(t));
    } catch (const std::runtime_error &e) {
        throw std::runtime_error(std::string("Timer verification: ") + e.what() +
                                 (ack.empty() ? "" : "; write stage: " + ack));
    }
}

void set_keyboard_brightness(unsigned b, std::ostream *trace, bool force) {
    if (b > 100 || b % 25 != 0)
        throw std::invalid_argument("Brightness 0,25,50,75,100");
    OperationLock l;
    HidCollection h;
    init_keyboard(h, trace);
    auto old = read_timer(h, trace);
    validate_timer_state(old);
    if (old.brightness == b && !force) {
        note(trace, "Brightness already configured; no write");
        return;
    }
    std::string ack;
    try {
        (void)request(h, keyboard_write(b, old.timeout), "Brightness WRITE", trace, [](const Report &r) {
            validate_keyboard_write_ack(r);
            return true;
        });
    } catch (const std::runtime_error &e) {
        ack = e.what();
        note(trace, "Write stage error: " + ack);
    }
    Sleep(20);
    try {
        auto now = read_timer(h, trace);
        if (now.state != 1 || now.brightness != b)
            throw std::runtime_error("Brightness readback mismatch");
        note(trace, "READBACK VERIFIED: brightness=" + std::to_string(b));
    } catch (const std::runtime_error &e) {
        throw std::runtime_error(std::string("Brightness verification: ") + e.what() +
                                 (ack.empty() ? "" : "; write stage: " + ack));
    }
}
}
