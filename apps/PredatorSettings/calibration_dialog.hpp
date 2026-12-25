#pragma once
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/calibration_dialog.hpp>
namespace calibration_dialog {using nexus::ui::calibration_dialog::confirm;}
#else
#include "calibration_confirm.hpp"
#include "dark_ui.hpp"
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
    static LRESULT CALLBACK guard(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
        auto &d = *reinterpret_cast<Dialog *>(data);
        switch (m) {
        case WM_NCDESTROY:
            RemoveWindowSubclass(h, guard, id);
            break;
        case WM_GETDLGCODE:
            if (l) {
                auto msg = reinterpret_cast<MSG *>(l);
                if (msg->wParam == VK_SPACE || msg->wParam == VK_RETURN)
                    return DLGC_WANTMESSAGE;
            }
            break;
        case WM_LBUTTONDOWN:
            d.seq.press();
            break;
        case WM_LBUTTONDBLCLK:
            d.seq.disarm();
            return 0;
        case WM_LBUTTONUP: {
            RECT r{};
            GetClientRect(h, &r);
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            if (PtInRect(&r, pt) && d.seq.release())
                PostMessageW(GetParent(h), advanced, 0, 0);
            else
                d.seq.disarm();
            break;
        }
        case WM_KEYDOWN:
            if (w == VK_SPACE || w == VK_RETURN) {
                if (!(l & (1LL << 30)))
                    d.seq.press();
                return 0;
            }
            break;
        case WM_KEYUP:
            if (w == VK_SPACE || w == VK_RETURN) {
                if (d.seq.release())
                    PostMessageW(GetParent(h), advanced, 0, 0);
                return 0;
            }
            break;
        case WM_KILLFOCUS:
        case WM_CANCELMODE:
        case WM_CAPTURECHANGED:
            d.seq.disarm();
            break;
        }
        return DefSubclassProc(h, m, w, l);
    }

    static bool init(HWND h, RECT r, unsigned dpi, void *p) noexcept {
        auto &d = *static_cast<Dialog *>(p);
        d.content = r;
        d.dpi = dpi;
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        int width = r.right - r.left;
        if (width < px(240) || r.bottom - r.top < px(100))
            return false;
        gdi_engine::ActionPresentation ap;
        ap.glyph = gdi_engine::Action::Cancel;
        d.cancel = gdi_engine::create_action_button(h, 2, L"Cancelar", ap);
        ap.glyph = gdi_engine::Action::Accept;
        d.accept = gdi_engine::create_action_button(h, 1, L"Confirmar", ap);
        if (!d.accept || !d.cancel)
            return false;
        int bw = (width - px(6)) / 2, y = r.bottom - px(30);
        gdi_engine::place(d.accept, r.left, y, bw, px(30));
        gdi_engine::place(d.cancel, r.left + bw + px(6), y, width - bw - px(6), px(30));
        for (auto c : {d.accept, d.cancel})
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(d.font), TRUE);
        return SetWindowSubclass(d.accept, guard, 1, reinterpret_cast<DWORD_PTR>(&d)) != FALSE;
    }

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
        auto &d = *static_cast<Dialog *>(p);
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        gdi_engine::DrawContext ctx(dc, dpi, t);
        wchar_t text[80]{};
        swprintf_s(text, L"Calibración de batería · %u de 10", (std::min)(d.seq.count + 1, 10u));
        ctx.text({r.left, r.top, r.right, r.top + px(22)}, text, d.font, t.text,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        int n = (r.right - r.left - px(4) * 9) / 10;
        for (unsigned i = 0; i < 10; ++i)
            gdi_engine::fill(dc,
                             {r.left + int(i) * (n + px(4)), r.top + px(25),
                              r.left + int(i) * (n + px(4)) + n, r.top + px(29)},
                             i < d.seq.count ? t.accent : t.border);
        ctx.text({r.left + px(6), r.top + px(35), r.right - px(6), r.bottom - px(36)},
                 messages[(std::min)(d.seq.count, 9u)], d.font, t.text,
                 DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    }

    static bool message(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT &out, void *p) noexcept {
        auto &d = *static_cast<Dialog *>(p);
        if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
            if (reinterpret_cast<HWND>(l) == d.cancel) {
                d.seq.cancel();
                SendMessageW(h, WM_CLOSE, 0, 0);
            }
            out = 0;
            return true;
        }
        if (m == advanced) {
            if (d.seq.complete()) {
                d.confirmed = true;
                SendMessageW(h, WM_CLOSE, 0, 0);
            } else {
                SetWindowTextW(d.accept, d.seq.count == 9 ? L"Iniciar calibración" : L"Confirmar");
                SetFocus(d.cancel);
                InvalidateRect(h, nullptr, FALSE);
            }
            out = 0;
            return true;
        }
        return false;
    }
};

inline bool confirm(HWND anchor, HFONT font) {
    Dialog d;
    d.font = font;
    gdi_engine::PopupPanelConfig cfg;
    cfg.title = L"Calibración de batería";
    cfg.width = 390;
    cfg.height = 142;
    cfg.prefer_above = true;
    cfg.context = &d;
    cfg.initialize = Dialog::init;
    cfg.paint = Dialog::paint;
    cfg.message = Dialog::message;
    return gdi_engine::show_popup_panel(anchor, cfg) && d.confirmed && d.seq.complete();
}
}

#endif
