#pragma once
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/ui_status.hpp>
#else
#pragma once
#include <windows.h>

namespace ui_status {
inline constexpr UINT message = WM_APP + 27, context_message = WM_APP + 117;

inline void show(HWND h, const wchar_t *text) {
    SendMessageW(GetAncestor(h, GA_ROOT), message, 0, reinterpret_cast<LPARAM>(text));
}

inline void context(HWND h, const wchar_t *text) {
    SendMessageW(GetAncestor(h, GA_ROOT), context_message, 0, reinterpret_cast<LPARAM>(text));
}
}

#endif
