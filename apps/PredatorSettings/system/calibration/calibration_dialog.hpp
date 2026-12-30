#pragma once
#include "calibration_confirm.hpp"
#include "ui/dark_ui.hpp"
#include <GDIPopup.hpp>
#include <array>

namespace calibration_dialog {
struct Dialog {
    calibration_confirm::Sequence seq;
    HFONT font{};
    HWND accept{}, cancel{};
    RECT content{};
    unsigned dpi = 96;
    bool confirmed = false;
    static constexpr UINT advanced = WM_APP + 192;
    static constexpr const wchar_t *messages[] = {
        L"La calibración realiza un ciclo de descarga y carga.",
        L"El procedimiento puede durar varias horas.",
        L"Mantén conectado el cargador original de CA.",
        L"Guarda tus documentos y trabajos abiertos.",
        L"Evita actualizaciones del sistema durante el procedimiento.",
        L"No desconectes el cargador durante la calibración.",
        L"Evita apagar, reiniciar o suspender el equipo.",
        L"La calibración no recupera capacidad perdida por desgaste.",
        L"Confirma que deseas realizar voluntariamente este procedimiento.",
        L"Última confirmación. ¿Deseas iniciar la calibración?"};

    // Accept only independent mouse/keyboard activations. Native BN_CLICKED alone is insufficient:
    // a default-button Enter or an autorepeat must never advance this sequence.
    static LRESULT CALLBACK guard(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data);

    static bool init(HWND h, RECT r, unsigned dpi, void *p) noexcept;

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept;

    static bool message(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT &out, void *p) noexcept;
};

bool confirm(HWND anchor, HFONT font);
}
