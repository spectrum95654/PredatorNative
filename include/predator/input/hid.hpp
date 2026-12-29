#pragma once
#include "predator/protocol/protocol.hpp"
#include <windows.h>
#include <string>

namespace predator {
class HidCollection {
    HANDLE h_ = INVALID_HANDLE_VALUE;

public:
    explicit HidCollection(bool button = false);
    ~HidCollection();
    HidCollection(const HidCollection &) = delete;
    HidCollection &operator=(const HidCollection &) = delete;
    void send_feature(Report tx);
    Report receive_feature();
    Report exchange(Report tx, DWORD settle_ms = 20);
    bool wait_profile_button(DWORD timeout_ms, HANDLE stop = nullptr);

private:
    bool button_;
};
}
