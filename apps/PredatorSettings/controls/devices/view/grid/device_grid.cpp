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
    if (index >= rows.size() || rows[index].item < 0)
        return;

    const Row row = rows[index];
    const Item &item = groups[row.group].items[row.item];
    const auto t = gdi_engine::theme_for_window(window);
    auto px = [this](int n) { return gdi_engine::scale(n, dpi); };
    const RECT r = d.rcItem;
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

    const int text_left = r.left + px(38);
    const int title_top = r.top + px(4);
    const int title_bottom = r.top + px(27);
    const int detail_top = r.top + px(27);
    const int detail_bottom = r.top + px(49);
    const int icon_y = r.top + px(26);
    gdi_engine::draw(d.hDC, r.left + px(18), icon_y, px(19), icon,
                     item.state == devices_core::State::Problem ? RGB(218, 88, 88) : t.accent, t.surface);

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

    gdi_engine::DrawContext c(d.hDC, dpi, t);
    constexpr UINT left_flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
    c.text({text_left, title_top, r.right - px(30), title_bottom}, title.c_str(), font, t.text, left_flags);
    c.text({r.right - px(27), title_top, r.right - px(10), title_bottom}, expanded ? L"−" : L"+", font, t.muted,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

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

    if (d.itemState & ODS_FOCUS) {
        RECT focus = r;
        InflateRect(&focus, -px(3), -px(3));
        DrawFocusRect(d.hDC, &focus);
    }

    // Thin separators keep the device inventory readable without card borders.
    gdi_engine::fill(d.hDC, {r.left + px(10), r.bottom - px(1), r.right - px(10), r.bottom}, t.border);

    if (expanded) {
        const auto metadata = expanded_metadata(item);
        const int first_top = r.top + px(54);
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
}
} // namespace devices_panel
