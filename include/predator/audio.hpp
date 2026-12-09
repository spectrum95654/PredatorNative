#pragma once
#include <windows.h>
#include <memory>
namespace predator {
bool default_microphone_muted();
// Current default capture endpoint, eConsole. Posts only actual mute changes.
// Caller rebinds after device change and destroys monitor before receiver HWND.
class MicMuteMonitor {
 struct Impl;std::unique_ptr<Impl> impl_;
public:
 MicMuteMonitor(HWND receiver,UINT message);~MicMuteMonitor();
 MicMuteMonitor(const MicMuteMonitor&)=delete;MicMuteMonitor& operator=(const MicMuteMonitor&)=delete;
};
// Posts a private message when default capture endpoint changes; caller recreates mute monitor.
class MicDeviceMonitor {
 struct Impl;std::unique_ptr<Impl> impl_;
public:
 MicDeviceMonitor(HWND receiver,UINT message);~MicDeviceMonitor();
 MicDeviceMonitor(const MicDeviceMonitor&)=delete;MicDeviceMonitor& operator=(const MicDeviceMonitor&)=delete;
};
}
