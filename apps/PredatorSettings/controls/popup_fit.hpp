#pragma once
#include <windows.h>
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

// Aplica el desplazamiento a una fila; false si no cabe entera y debe ocultarse.
inline bool scroll_row(const gdi_engine::ScrollBar &bar, int &top, int height, int header) {
    top -= bar.position();
    return !bar.visible() || (top >= header && top + height <= popup_limit);
}

inline bool popup_scrolled(UINT m, WPARAM w, LPARAM l, gdi_engine::ScrollBar &bar) {
    if (m == WM_MOUSEWHEEL)
        return bar.wheel(GET_WHEEL_DELTA_WPARAM(w));
    return m == WM_NOTIFY && reinterpret_cast<NMHDR *>(l)->code == gdi_engine::GDI_ENGINE_SCROLL_CHANGED;
}
