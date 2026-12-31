#include "../../devices_panel.hpp"

namespace devices_panel {
namespace {

std::wstring state_label(devices_core::State state) {
    switch (state) {
    case devices_core::State::Connected: return L"Conectado";
    case devices_core::State::Paired: return L"Emparejado";
    case devices_core::State::Disconnected: return L"Desconectado";
    case devices_core::State::Available: return L"Disponible";
    case devices_core::State::Disabled: return L"Deshabilitado";
    case devices_core::State::Problem: return L"Problema";
    default: return {};
    }
}

std::wstring secondary_text(const Item &item) {
    std::wstring value = item.detail;
    const auto state = state_label(item.state);
    if (!state.empty() && value.find(state) == std::wstring::npos) {
        if (!value.empty())
            value += L" · ";
        value += state;
    }
    return value;
}

} // namespace

void Panel::draw(const DRAWITEMSTRUCT &d) const {
    const size_t index = d.CtlID - 1000;
    if (index >= rows.size())
        return;

    const Row row = rows[index];
    const auto t = gdi_engine::theme_for_window(window);
    auto px = [this](int n) { return gdi_engine::scale(n, dpi); };
    const RECT r = d.rcItem;
    gdi_engine::DrawContext c(d.hDC, dpi, t);
    constexpr UINT left_flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
    const auto mark = [&](bool open, int height) {
        c.text({r.right - px(27), r.top, r.right - px(10), r.top + px(height)}, open ? L"−" : L"+", font, t.muted,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };
    const auto focus_and_line = [&] {
        // El contorno de foco solo aparece al navegar con el teclado.
        if ((d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT)) {
            RECT focus = r;
            InflateRect(&focus, -px(3), -px(3));
            DrawFocusRect(d.hDC, &focus);
        }
        gdi_engine::fill(d.hDC, {r.left + px(10), r.bottom - px(1), r.right - px(10), r.bottom}, t.border);
    };

    if (row.item < 0) { // Título del grupo.
        const auto &group = groups[row.group];
        const bool open = row.group == open_group;
        gdi_engine::fill(d.hDC, r, t.surface);
        gdi_engine::draw(d.hDC, r.left + px(14), r.top + px(16), px(15), group.icon, open ? t.accent : t.muted,
                         t.surface);
        c.text({r.left + px(29), r.top, r.right - px(62), r.bottom}, group.title, font, t.text, left_flags);
        const std::wstring count = std::to_wstring(group.items.size());
        c.text({r.right - px(60), r.top, r.right - px(32), r.bottom}, count.c_str(), font, t.muted,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        mark(open, 32);
        focus_and_line();
        return;
    }

    const Item &item = groups[row.group].items[row.item];
    const auto id = devices_core::Registry::identity(item.category, item.key);
    const bool expanded = id == expanded_id;

    gdi_engine::fill(d.hDC, r, t.surface);
    if (expanded)
        gdi_engine::fill(d.hDC, {r.left, r.top, r.left + px(3), r.bottom}, t.accent);

    auto icon = groups[row.group].icon;
    if (item.title.find(L"Mouse") != std::wstring::npos || item.title.find(L"mouse") != std::wstring::npos)
        icon = gdi_engine::Glyph::Mouse;
    else if (row.group == 4)
        icon = begins(item.detail, L"Entrada") ? gdi_engine::Glyph::Microphone : gdi_engine::Glyph::Volume;
    else if (row.group == 5 && item.title.find(L"Wi-Fi") != std::wstring::npos)
        icon = gdi_engine::Glyph::Wifi;

    const int text_left = r.left + px(50);
    const int detail_top = r.top + px(28);
    const int detail_bottom = r.top + px(48);
    const bool inactive = item.state == devices_core::State::Disconnected ||
                          item.state == devices_core::State::Disabled;
    gdi_engine::draw(d.hDC, r.left + px(32), r.top + px(15), px(16), icon,
                     item.state == devices_core::State::Problem ? RGB(218, 88, 88)
                     : inactive                                 ? t.muted
                                                                : t.accent,
                     t.surface);

    std::wstring title = item.title;
    if (!item.detail.empty() && title.rfind(item.detail + L" · ", 0) == 0)
        title.erase(0, item.detail.size() + 3);
    // Keep connection state visually separate so Connected can use green
    // without tinting the whole device row.
    const std::wstring state = state_label(item.state);
    std::wstring detail = item.detail;
    if (!state.empty()) {
        const auto state_pos = detail.rfind(state);
        if (state_pos != std::wstring::npos) {
            detail.erase(state_pos, state.size());
            while (!detail.empty() && (detail.front() == L' ' || detail.front() == L'·'))
                detail.erase(detail.begin());
            while (!detail.empty() && (detail.back() == L' ' || detail.back() == L'·'))
                detail.pop_back();
        }
    }

    c.text({text_left, r.top, r.right - px(30), r.top + px(30)}, title.c_str(), font, t.text, left_flags);
    mark(expanded, 30);
    if (!expanded) {
        focus_and_line();
        return;
    }

    int detail_right = r.right - px(12);
    if (!state.empty()) {
        SIZE state_size{};
        const HGDIOBJ previous = SelectObject(d.hDC, font);
        GetTextExtentPoint32W(d.hDC, state.c_str(), static_cast<int>(state.size()), &state_size);
        SelectObject(d.hDC, previous);
        const int state_width = (std::max<int>)(px(58), static_cast<int>(state_size.cx) + px(4));
        const int state_left = detail_right - state_width;
        const COLORREF state_color = item.state == devices_core::State::Connected
                                         ? RGB(60, 179, 113)
                                         : item.state == devices_core::State::Problem ? RGB(218, 88, 88) : t.muted;
        c.text({state_left, detail_top, detail_right, detail_bottom}, state.c_str(), font, state_color,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        detail_right = state_left - px(8);
    }
    if (!detail.empty())
        c.text({text_left, detail_top, detail_right, detail_bottom}, detail.c_str(), font, t.muted, left_flags);

    focus_and_line();

    const auto metadata = expanded_metadata(item);
    const int first_top = r.top + px(52);
    const int cell_gap = px(12);
    const int cell_width = (r.right - text_left - px(10) - cell_gap) / 2;
    for (size_t i = 0; i < metadata.size(); ++i) {
        const size_t column = i % 2;
        const size_t line = i / 2;
        const int left = text_left + static_cast<int>(column) * (cell_width + cell_gap);
        const int top = first_top + static_cast<int>(line) * px(18);
        const std::wstring text = metadata[i].first + L": " + metadata[i].second;
        c.text({left, top, left + cell_width, top + px(18)}, text.c_str(), font, t.muted,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
}
} // namespace devices_panel
