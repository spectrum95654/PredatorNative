#pragma once
#include <windows.h>
#include <GDIDropdownModel.hpp>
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
