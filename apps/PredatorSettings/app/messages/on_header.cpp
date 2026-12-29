// Avisos y reloj de la cabecera.
#include "handlers.hpp"

namespace app::messages {
std::optional<LRESULT> on_header(HWND h, UINT msg, WPARAM, LPARAM l) {
    switch (msg) {
    case ui_status::context_message: {
        auto text = reinterpret_cast<const wchar_t *>(l);
        ui.header_context = text ? text : L"";
        if (ui.header_notice.empty())
            ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
        return 0;
    }
    case ui_status::message: {
        auto text = reinterpret_cast<const wchar_t *>(l);
        auto kind = gdi_engine::NoticeKind::Info;
        std::wstring_view v = text ? text : L"";
        if (v.find(L"Error") != v.npos)
            kind = gdi_engine::NoticeKind::Error;
        else if (v.find(L"No se") != v.npos || v.find(L"sin confirmar") != v.npos ||
                 v.find(L"no confirmado") != v.npos || v.find(L"no aplicad") != v.npos)
            kind = gdi_engine::NoticeKind::Warning;
        else if (v.find(L"aplicad") != v.npos || v.find(L"guardad") != v.npos)
            kind = gdi_engine::NoticeKind::Success;
        auto rank = [](auto k) {
            return k == gdi_engine::NoticeKind::Error     ? 3
                   : k == gdi_engine::NoticeKind::Warning ? 2
                   : k == gdi_engine::NoticeKind::Success ? 1
                                                          : 0;
        };
        if (!v.empty() && !ui.header_notice.empty() && rank(kind) < rank(ui.header_notice_kind))
            return 0;
        KillTimer(h, HEADER_NOTICE_TICK);
        ui.header_notice = v;
        ui.header_notice_kind = kind;
        if (v.empty())
            ui.header.set_status(gdi_engine::NoticeKind::Info, ui.header_context.c_str());
        else {
            ui.header.set_status(kind, ui.header_notice.c_str());
            SetTimer(h, HEADER_NOTICE_TICK, 4500, nullptr);
        }
        return 0;
    }
    case WM_TIMECHANGE:
        refresh_header_clock(h);
        return 0;
    }
    return std::nullopt;
}
}
