#pragma once
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <GDIDropdownModel.hpp>
#include <GDIScrollBar.hpp>
#include <GDITheme.hpp>
#include <detail/GDIPopupFrame.hpp>

// Ajusta un panel flotante a su contenido (ancho y alto lógicos de 96 DPI)
// sin mover los bordes pegados al botón que lo abrió.
inline void fit_popup(HWND window, HWND anchor, unsigned dpi, RECT &area, int wide, int content) {
    RECT w{}, a{};
    GetWindowRect(window, &w);
    GetWindowRect(anchor, &a);
    const int width = gdi_engine::scale(wide, dpi) + 2 * gdi_engine::popup_content_inset(dpi);
    const int height = gdi_engine::scale(content, dpi) + 2 * gdi_engine::popup_content_inset(dpi);
    area.right = area.left + gdi_engine::scale(wide, dpi);
    if (height == w.bottom - w.top && width == w.right - w.left)
        return;
    int top = w.bottom <= a.top ? w.bottom - height : w.top;
    MONITORINFO monitor{sizeof(monitor)};
    if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor) &&
        top < monitor.rcWork.top)
        top = monitor.rcWork.top;
    // El panel crece tras abrirse hacia abajo: se mantiene sobre la barra de tareas.
    if (monitor.rcWork.bottom > 0 && top + height > monitor.rcWork.bottom)
        top = monitor.rcWork.bottom - height;
    int left = w.right - width;
    if (left < monitor.rcWork.left)
        left = monitor.rcWork.left;
    SetWindowPos(window, nullptr, left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    gdi_engine::detail::shape_popup(window, width, height, dpi);
}

// Alto lógico máximo: a partir de aquí el cuerpo, bajo la cabecera fija, se desplaza.
constexpr int popup_limit = 440;

inline void fit_scroll(HWND window, HWND anchor, unsigned dpi, RECT &area, int wide, int content, int header,
                       gdi_engine::ScrollBar &bar) {
    const bool over = content > popup_limit;
    fit_popup(window, anchor, dpi, area, wide + (over ? 18 : 0), over ? popup_limit : content);
    area.right = area.left + gdi_engine::scale(wide, dpi);
    if (!bar.hwnd())
        bar.create(window, 900, gdi_engine::Axis::Vertical, gdi_engine::theme_for_window(window));
    bar.set_range(over ? content - header : 0, over ? popup_limit - header : 0, 30);
    if (over)
        bar.place(area.right + gdi_engine::scale(4, dpi), area.top + gdi_engine::scale(header, dpi),
                  gdi_engine::scale(popup_limit - header, dpi), dpi);
}

// Coloca un control del cuerpo desplazable. Lo que sobresale se recorta en vez de ocultarse,
// así no quedan huecos. left y width en píxeles; top, height y header, lógicos.
// Termina el cambio con redraw_popup: aquí no se pinta nada, para no parpadear.
inline void place_row(HWND control, const gdi_engine::ScrollBar &bar, const RECT &area, unsigned dpi, int left,
                      int top, int width, int height, int header, bool used) noexcept {
    const int y = area.top + gdi_engine::scale(top - bar.position(), dpi);
    const int tall = gdi_engine::scale(height, dpi);
    int from = 0, to = tall;
    if (bar.visible()) {
        const int view_top = area.top + gdi_engine::scale(header, dpi) - y;
        const int view_bottom = area.top + gdi_engine::scale(popup_limit, dpi) - y;
        if (view_top > from)
            from = view_top;
        if (view_bottom < to)
            to = view_bottom;
    }
    const bool visible = used && to > from;
    if (visible) {
        HRGN region = from > 0 || to < tall ? CreateRectRgn(0, from, width, to) : nullptr;
        if (!SetWindowRgn(control, region, FALSE) && region)
            DeleteObject(region);
    }
    RECT now{};
    GetWindowRect(control, &now);
    MapWindowPoints(nullptr, GetParent(control), reinterpret_cast<POINT *>(&now), 2);
    const bool shown = (GetWindowLongPtrW(control, GWL_STYLE) & WS_VISIBLE) != 0;
    if (shown == visible && (!visible || (now.left == left && now.top == y && now.right - now.left == width &&
                                          now.bottom - now.top == tall)))
        return; // Sin cambios: no cierra el aviso emergente.
    SetWindowPos(control, nullptr, left, y, width, tall,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOCOPYBITS |
                     (visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
}

// Pinta de una vez la ventana y sus controles ya colocados.
inline void redraw_popup(HWND window) noexcept {
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

inline constexpr UINT popup_reveal = WM_APP + 0x3B0, popup_load = WM_APP + 0x3B1;

inline LRESULT CALLBACK popup_reveal_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    if (m == popup_reveal) {
        redraw_popup(h);
        const BOOL off = FALSE;
        DwmSetWindowAttribute(h, DWMWA_CLOAK, &off, sizeof(off));
        return 0;
    }
    if (m == WM_NCDESTROY)
        RemoveWindowSubclass(h, popup_reveal_proc, id);
    return DefSubclassProc(h, m, w, l);
}

// Mantiene oculta la ventana hasta su primer pintado completo: sin destello blanco.
inline void reveal_when_painted(HWND window) noexcept {
    const BOOL on = TRUE;
    if (!SetWindowSubclass(window, popup_reveal_proc, 2, 0))
        return;
    DwmSetWindowAttribute(window, DWMWA_CLOAK, &on, sizeof(on));
    PostMessageW(window, popup_reveal, 0, 0);
}

inline bool popup_scrolled(UINT m, WPARAM w, LPARAM l, gdi_engine::ScrollBar &bar) {
    if (m == WM_MOUSEWHEEL) { // La barra ya avisa por WM_NOTIFY: recolocar solo una vez.
        bar.wheel(GET_WHEEL_DELTA_WPARAM(w));
        return false;
    }
    return m == WM_NOTIFY && reinterpret_cast<NMHDR *>(l)->code == gdi_engine::GDI_ENGINE_SCROLL_CHANGED;
}
