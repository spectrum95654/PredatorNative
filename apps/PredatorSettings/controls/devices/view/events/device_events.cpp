#include "../../devices_panel.hpp"

namespace devices_panel {

void Panel::notify() noexcept {
    auto h = receiver.load();
    if (h && !pending.exchange(true)) {
        if (!PostMessageW(h, changed, 0, 0))
            pending = false;
    }
}

DWORD CALLBACK Panel::pnp_event(HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION, PCM_NOTIFY_EVENT_DATA,
                                DWORD) {
    static_cast<Panel *>(context)->notify();
    return ERROR_SUCCESS;
}

void CALLBACK Panel::net_event(PVOID context, PMIB_IPINTERFACE_ROW, MIB_NOTIFICATION_TYPE) {
    static_cast<Panel *>(context)->notify();
}

void CALLBACK Panel::address_event(PVOID context, PMIB_UNICASTIPADDRESS_ROW, MIB_NOTIFICATION_TYPE) {
    static_cast<Panel *>(context)->notify();
}

bool Panel::message(HWND, UINT m, WPARAM w, LPARAM l, LRESULT &out, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    try {
        if (m == WM_DRAWITEM) {
            s.draw(*reinterpret_cast<const DRAWITEMSTRUCT *>(l));
            out = TRUE;
            return true;
        }
        if (popup_scrolled(m, w, l, s.bar)) {
            s.layout();
            out = 0;
            return true;
        }
        if (m == changed || m == WM_DEVICECHANGE || m == WM_DISPLAYCHANGE) {
            s.pending = false;
            s.audio.RefreshDevices();
            s.refresh();
            out = 0;
            return true;
        }
    } catch (...) {
        return false;
    }
    return false;
}
} // namespace devices_panel
