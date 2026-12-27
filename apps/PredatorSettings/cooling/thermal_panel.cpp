#include "cooling/thermal_panel.hpp"

namespace thermal_panel {

// Presence means exclusive control. No handle or polling is retained by the GUI.
bool active() noexcept {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, predator_ipc::thermal_gate);
    if (h) {
        CloseHandle(h);
        return true;
    }
    return GetLastError() != ERROR_FILE_NOT_FOUND;
}
}
