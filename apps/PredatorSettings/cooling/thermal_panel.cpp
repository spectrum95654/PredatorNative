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

namespace thermal_panel {

int Panel::px(int n) const {
    return MulDiv(n, dpi, 96);
}

int Panel::graph_top() const {
    return predator::settings::layout::thermal_graph_top(expanded);
}

int Panel::graph_height() const {
    return predator::settings::layout::thermal_graph_height(expanded);
}

int Panel::height() const {
    return base_height + predator::settings::layout::thermal_status_height;
}

thermal_model::Profile &Panel::profile() {
    return draft.slots[draft.selected];
}

void Panel::append(HWND h, const std::wstring &s) {
    SendMessageW(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s.c_str()));
}

bool Panel::visible() const {
    return panel && IsWindowVisible(panel) && !IsIconic(GetParent(panel));
}
}
