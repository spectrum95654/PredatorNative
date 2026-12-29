#include "ui_status.hpp"

namespace ui_status {

void show(HWND h, const wchar_t *text) {
    SendMessageW(GetAncestor(h, GA_ROOT), message, 0, reinterpret_cast<LPARAM>(text));
}

void context(HWND h, const wchar_t *text) {
    SendMessageW(GetAncestor(h, GA_ROOT), context_message, 0, reinterpret_cast<LPARAM>(text));
}
}
