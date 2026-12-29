#pragma once
#include <windows.h>
#include <memory>
#include <string>

namespace predator {
bool default_microphone_muted();
// Applies to every active capture endpoint. False if any of them did not accept it;
// their names are appended to *failed.
bool set_all_microphones_muted(bool muted, std::wstring *failed = nullptr);

// Current default capture endpoint, eConsole. Posts only actual mute changes.
// Caller rebinds after device change and destroys monitor before receiver HWND.
class MicMuteMonitor {
    struct Impl;
    std::unique_ptr<Impl> impl_;

public:
    MicMuteMonitor(HWND receiver, UINT message);
    ~MicMuteMonitor();
    MicMuteMonitor(const MicMuteMonitor &) = delete;
    MicMuteMonitor &operator=(const MicMuteMonitor &) = delete;
};

// Posts a private message: wParam 0 when the default capture endpoint changes (caller
// recreates the mute monitor), wParam 1 when an audio endpoint is added or activated.
class MicDeviceMonitor {
    struct Impl;
    std::unique_ptr<Impl> impl_;

public:
    MicDeviceMonitor(HWND receiver, UINT message);
    ~MicDeviceMonitor();
    MicDeviceMonitor(const MicDeviceMonitor &) = delete;
    MicDeviceMonitor &operator=(const MicDeviceMonitor &) = delete;
};
}
