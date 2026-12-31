#include "../../devices_panel.hpp"

namespace devices_panel {

void Panel::notify(unsigned mask) noexcept {
    if (!mask)
        return;
    dirty.fetch_or(mask, std::memory_order_relaxed);
    const auto h = receiver.load(std::memory_order_acquire);
    if (h && !pending.exchange(true, std::memory_order_acq_rel)) {
        if (!PostMessageW(h, changed, 0, 0))
            pending.store(false, std::memory_order_release);
    }
}

DWORD CALLBACK Panel::pnp_event(HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION, PCM_NOTIFY_EVENT_DATA,
                                DWORD) {
    // PnP changes can affect serial ports, USB, USB4, Bluetooth, audio and disks.
    // Display changes have their own WM_DISPLAYCHANGE notification.
    static_cast<Panel *>(context)->notify(RefreshPnp | RefreshBluetooth | RefreshAudio | RefreshStorage);
    return ERROR_SUCCESS;
}

void CALLBACK Panel::net_event(PVOID context, PMIB_IPINTERFACE_ROW, MIB_NOTIFICATION_TYPE) {
    static_cast<Panel *>(context)->notify(RefreshNetwork);
}

void CALLBACK Panel::address_event(PVOID context, PMIB_UNICASTIPADDRESS_ROW, MIB_NOTIFICATION_TYPE) {
    static_cast<Panel *>(context)->notify(RefreshNetwork);
}

bool Panel::message(HWND, UINT m, WPARAM w, LPARAM l, LRESULT &out, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    try {
        if (m == WM_DRAWITEM) {
            gdi_engine::paint_owner_item(*reinterpret_cast<const DRAWITEMSTRUCT *>(l),
                                         [&](const DRAWITEMSTRUCT &item) { s.draw(item); });
            out = TRUE;
            return true;
        }
        if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
            const int id = LOWORD(w) - 1000;
            if (id >= 0 && static_cast<size_t>(id) < s.rows.size()) {
                const Row row = s.rows[id];
                if (row.item < 0) { // Un solo grupo desplegado; cambiar cierra también el dispositivo.
                    s.open_group = s.open_group == row.group ? -1 : row.group;
                    s.expanded_id.clear();
                } else {
                    const Item &item = s.groups[row.group].items[row.item];
                    const auto identity = devices_core::Registry::identity(item.category, item.key);
                    s.expanded_id = s.expanded_id == identity ? std::wstring{} : identity;
                }
                s.layout();
                // Lo recién pulsado debe quedar a la vista tras plegar lo demás.
                if (s.bar.visible() && (s.tops[id] - s.bar.position() < Panel::margin ||
                                        s.tops[id] + s.row_height(id) - s.bar.position() > popup_limit)) {
                    s.bar.set_position(s.tops[id] - Panel::margin);
                    s.layout();
                }
            }
            out = 0;
            return true;
        }
        if (popup_scrolled(m, w, l, s.bar)) {
            s.layout();
            out = 0;
            return true;
        }
        if (m == changed) {
            // PnP and network providers often report bursts for one physical action.
            // Debounce on the UI thread while keeping all callbacks non-blocking.
            KillTimer(s.window, refresh_timer);
            SetTimer(s.window, refresh_timer, 250, nullptr);
            out = 0;
            return true;
        }
        if (m == WM_TIMER && w == refresh_timer) {
            KillTimer(s.window, refresh_timer);
            const unsigned mask = s.dirty.exchange(RefreshNone, std::memory_order_acq_rel);
            s.pending.store(false, std::memory_order_release);
            s.refresh(mask);
            // An event may have arrived between taking the dirty mask and clearing
            // the pending flag. Make sure that work is not stranded.
            if (s.dirty.load(std::memory_order_acquire) &&
                !s.pending.exchange(true, std::memory_order_acq_rel) &&
                !PostMessageW(s.window, changed, 0, 0))
                s.pending.store(false, std::memory_order_release);
            out = 0;
            return true;
        }
        if (m == WM_DISPLAYCHANGE) {
            s.notify(RefreshDisplay);
            out = 0;
            return true;
        }
        if (m == WM_DEVICECHANGE) {
            s.notify(RefreshPnp | RefreshBluetooth | RefreshDisplay | RefreshAudio | RefreshStorage);
            out = 0;
            return true;
        }
    } catch (...) {
        return false;
    }
    return false;
}
} // namespace devices_panel
