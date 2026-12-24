#pragma once
#include <windows.h>

// Mensajes que las páginas envían a la ventana principal.
namespace ui_messages {
inline constexpr UINT layout_changed = WM_APP + 2;
}
