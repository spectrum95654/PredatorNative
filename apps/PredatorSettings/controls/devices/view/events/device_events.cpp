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
    static_cast<Panel *>(context)->notify(RefreshPnp | RefreshStorage);
    return ERROR_SUCCESS;
}

void CALLBACK Panel::net_event(PVOID context, PMIB_IPINTERFACE_ROW, MIB_NOTIFICATION_TYPE) {
    static_cast<Panel *>(context)->notify(RefreshNetwork);
}

void CALLBACK Panel::address_event(PVOID context, PMIB_UNICASTIPADDRESS_ROW, MIB_NOTIFICATION_TYPE) {
    static_cast<Panel *>(context)->notify(RefreshNetwork);
}

bool Panel::copy_at(size_t index, POINT pt, int width) {
    auto px = [this](int n) { return gdi_engine::scale(n, dpi); };
    if (pt.x < width - px(40) || pt.x > width - px(10) || pt.y < px(item_h + 4))
        return false;
    const int line = (pt.y - px(item_h + 4)) / px(line_h);
    const auto data = card_metadata(groups[rows[index].group].items[rows[index].item]);
    if (line >= static_cast<int>(data.size()) || !copyable(data[line].first) || !OpenClipboard(window))
        return false;
    const auto &text = data[line].second;
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        if (void *target = GlobalLock(memory)) {
            std::memcpy(target, text.c_str(), bytes);
            GlobalUnlock(memory);
        }
        EmptyClipboard();
        if (SetClipboardData(CF_UNICODETEXT, memory))
            copied_line = line;
        else
            GlobalFree(memory);
    }
    CloseClipboard();
    InvalidateRect(canvas, nullptr, FALSE);
    return true;
}

void Panel::activate(int id, const POINT *mouse) {
    if (id < 0 || static_cast<size_t>(id) >= rows.size())
        return;
    focus_row = id;
    const Row row = rows[id];
    if (row.item < 0) { // Un solo grupo desplegado; cambiar cierra también el dispositivo.
        open_group = open_group == row.group ? -1 : row.group;
        expanded_id.clear();
    } else {
        const Item &item = groups[row.group].items[row.item];
        const auto identity = devices_core::Registry::identity(item.category, item.key);
        if (mouse && expanded_id == identity) {
            RECT r{};
            GetClientRect(canvas, &r);
            const POINT local{mouse->x, mouse->y - gdi_engine::scale(tops[id] - bar.position() - margin, dpi)};
            if (copy_at(id, local, r.right))
                return;
        }
        expanded_id = expanded_id == identity ? std::wstring{} : identity;
    }
    copied_line = -1;
    layout();
    // Lo recién pulsado debe quedar a la vista tras plegar lo demás.
    if (bar.visible() && (tops[id] - bar.position() < margin || tops[id] + row_height(id) - bar.position() > popup_limit))
        bar.set_position(tops[id] - margin); // Su aviso vuelve a pintar.
}

void Panel::render(HDC dc) const {
    const auto t = gdi_engine::theme_for_window(window);
    RECT view{};
    GetClientRect(canvas, &view);
    gdi_engine::fill(dc, view, t.surface);
    if (rows.empty()) {
        gdi_engine::DrawContext c(dc, dpi, t);
        c.text(view, loaded ? L"No hay dispositivos para mostrar" : L"Buscando dispositivos…", font, t.muted,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        return;
    }
    for (size_t i = 0; i < rows.size() && i < tops.size(); ++i) {
        const int height = row_height(i);
        const int top = gdi_engine::scale(tops[i] - bar.position() - margin, dpi);
        const int bottom = top + gdi_engine::scale(height, dpi);
        if (!height || bottom <= 0 || top >= view.bottom)
            continue;
        DRAWITEMSTRUCT d{};
        d.CtlID = static_cast<UINT>(1000 + i);
        d.hDC = dc;
        d.rcItem = {0, top, view.right, bottom};
        if (keys && static_cast<int>(i) == focus_row && GetFocus() == canvas)
            d.itemState = ODS_FOCUS;
        draw(d);
    }
}

LRESULT CALLBACK Panel::canvas_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    auto &s = *reinterpret_cast<Panel *>(data);
    try {
        switch (m) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(h, &ps);
            RECT r{};
            GetClientRect(h, &r);
            gdi_engine::paint_region(dc, r, [&](HDC target) { s.render(target); });
            EndPaint(h, &ps);
            return 0;
        }
        case WM_LBUTTONUP: {
            const POINT pt{static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l))};
            s.keys = false;
            for (size_t i = 0; i < s.rows.size() && i < s.tops.size(); ++i) {
                const int top = gdi_engine::scale(s.tops[i] - s.bar.position() - margin, s.dpi);
                if (pt.y >= top && pt.y < top + gdi_engine::scale(s.row_height(i), s.dpi)) {
                    s.activate(static_cast<int>(i), &pt);
                    break;
                }
            }
            return 0;
        }
        case WM_GETDLGCODE: {
            const auto *msg = reinterpret_cast<const MSG *>(l);
            return DLGC_WANTARROWS | (msg && msg->wParam == VK_RETURN ? DLGC_WANTMESSAGE : 0);
        }
        case WM_KEYDOWN: {
            if (w == VK_UP || w == VK_DOWN) {
                const int step = w == VK_UP ? -1 : 1;
                for (int i = s.focus_row + step; i >= 0 && i < static_cast<int>(s.rows.size()); i += step)
                    if (s.row_height(i)) {
                        s.focus_row = i;
                        break;
                    }
                s.keys = true;
                if (s.bar.visible() && s.focus_row >= 0)
                    s.bar.set_position(s.tops[s.focus_row] - margin);
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
            if (w == VK_RETURN || w == VK_SPACE) {
                s.keys = true;
                s.activate(s.focus_row, nullptr);
                return 0;
            }
            break;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(h, canvas_proc, id);
            break;
        }
    } catch (...) {
    }
    return DefSubclassProc(h, m, w, l);
}

bool Panel::message(HWND, UINT m, WPARAM w, LPARAM l, LRESULT &out, void *p) noexcept {
    auto &s = *static_cast<Panel *>(p);
    try {
        if (m == scanned) {
            s.apply();
            out = 0;
            return true;
        }
        if (m == reveal) { // Ya pintada: se muestra sin destello blanco.
            redraw_popup(s.window);
            const BOOL off = FALSE;
            DwmSetWindowAttribute(s.window, DWMWA_CLOAK, &off, sizeof(off));
            out = 0;
            return true;
        }
        if (m == WM_MOUSEWHEEL) { // La barra ya avisa por WM_NOTIFY: recolocar solo una vez.
            out = 0;
            return s.bar.wheel(GET_WHEEL_DELTA_WPARAM(w));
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
            s.notify(RefreshPnp | RefreshDisplay | RefreshStorage);
            out = 0;
            return true;
        }
    } catch (...) {
        return false;
    }
    return false;
}
} // namespace devices_panel
