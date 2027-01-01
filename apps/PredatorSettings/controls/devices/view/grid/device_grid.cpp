#include "../../devices_panel.hpp"
#include <GDIStroke.hpp>
#include <GDIUI.hpp>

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

COLORREF mix(COLORREF base, COLORREF tone, int percent) {
    auto part = [percent](int a, int b) { return a + (b - a) * percent / 100; };
    return RGB(part(GetRValue(base), GetRValue(tone)), part(GetGValue(base), GetGValue(tone)),
               part(GetBValue(base), GetBValue(tone)));
}

void chevron(HDC dc, RECT bounds, unsigned dpi, COLORREF ink, int cx, int cy, bool open) {
    const double u = dpi / 96.0;
    gdi_engine::SmoothStroke stroke(dc, bounds, dpi, ink, {1.5, true});
    stroke.point({cx - (open ? 4 : 2) * u, cy - (open ? 2 : 4) * u});
    stroke.point({cx + (open ? 0 : 2) * u, cy + (open ? 2 : 0) * u});
    stroke.point({cx + (open ? 4 : -2) * u, cy + (open ? -2 : 4) * u});
}

gdi_engine::Glyph group_icon(devices_core::Category type, gdi_engine::Glyph fallback) {
    using C = devices_core::Category;
    using G = gdi_engine::Glyph;
    switch (type) {
    case C::Display: return G::DualMonitor;
    case C::Audio: return G::Volume;
    case C::PrinterScanner: return G::Printer;
    case C::Camera: return G::Camera;
    case C::Hid: return G::Mouse;
    default: return fallback;
    }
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
    constexpr UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
    const COLORREF neutral = mix(t.surface, t.text, 7);
    gdi_engine::fill(d.hDC, r, t.surface);

    const auto tile = [&](int x, int cy, gdi_engine::Glyph icon, COLORREF ink, COLORREF face) {
        gdi_engine::paint_rounded_frame(d.hDC, {x, cy - px(14), x + px(28), cy + px(14)}, px(8), t.surface,
                                        face, face);
        gdi_engine::draw(d.hDC, x + px(14), cy, px(16), icon, ink, face);
    };
    const auto focus = [&] {
        // El contorno de foco solo aparece al navegar con el teclado.
        if ((d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT)) {
            RECT f = r;
            InflateRect(&f, -px(3), -px(3));
            DrawFocusRect(d.hDC, &f);
        }
    };

    const auto &group = groups[row.group];
    if (row.item < 0) { // Título del grupo.
        const bool open = row.group == open_group;
        const COLORREF paper = open ? neutral : t.surface;
        const int cy = (r.top + r.bottom) / 2;
        if (open)
            gdi_engine::paint_rounded_frame(d.hDC, {r.left + px(2), r.top + px(2), r.right - px(2), r.bottom - px(2)},
                                            px(8), t.surface, paper, paper);
        tile(r.left + px(8), cy, group_icon(group.type, group.icon), open ? t.accent : t.muted,
             open ? mix(t.surface, t.accent, 16) : neutral);
        c.text({r.left + px(46), r.top, r.right - px(74), r.bottom}, group.title, font, t.text, flags);
        const RECT pill{r.right - px(66), cy - px(9), r.right - px(36), cy + px(9)};
        const COLORREF face = open ? t.surface : neutral;
        gdi_engine::paint_rounded_frame(d.hDC, pill, px(9), paper, face, face);
        const std::wstring count = std::to_wstring(group.items.size());
        c.text(pill, count.c_str(), font, t.muted, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        chevron(d.hDC, r, dpi, t.muted, r.right - px(20), cy, open);
        focus();
        return;
    }

    const Item &item = group.items[row.item];
    const bool expanded = devices_core::Registry::identity(item.category, item.key) == expanded_id;

    auto icon = group_icon(group.type, group.icon);
    if (item.title.find(L"Mouse") != std::wstring::npos || item.title.find(L"mouse") != std::wstring::npos)
        icon = gdi_engine::Glyph::Mouse;
    else if (group.type == devices_core::Category::Audio && begins(item.detail, L"Entrada"))
        icon = gdi_engine::Glyph::Microphone;
    else if (group.type == devices_core::Category::Network && item.title.find(L"Wi-Fi") != std::wstring::npos)
        icon = gdi_engine::Glyph::Wifi;

    const bool problem = item.state == devices_core::State::Problem;
    const bool inactive = item.state == devices_core::State::Disconnected ||
                          item.state == devices_core::State::Disabled;
    tile(r.left + px(16), r.top + px(item_h / 2), icon,
         problem ? RGB(218, 88, 88) : inactive ? t.muted : t.accent, neutral);

    std::wstring title = item.title;
    if (!item.detail.empty() && title.rfind(item.detail + L" · ", 0) == 0)
        title.erase(0, item.detail.size() + 3);
    const std::wstring state = state_label(item.state);
    std::wstring detail = item.detail;
    const auto state_pos = state.empty() ? std::wstring::npos : detail.rfind(state);
    if (state_pos != std::wstring::npos) {
        detail.erase(state_pos, state.size());
        while (!detail.empty() && (detail.front() == L' ' || detail.front() == L'·'))
            detail.erase(detail.begin());
        while (!detail.empty() && (detail.back() == L' ' || detail.back() == L'·'))
            detail.pop_back();
    }
    if (detail.empty())
        for (const auto &m : expanded_metadata(item))
            if (m.first == L"Conexión")
                detail = m.second;

    const int left = r.left + px(54), right = r.right - px(34);
    c.text({left, r.top + px(3), right, r.top + px(22)}, title.c_str(), font, t.text, flags);
    int x = left;
    if (!state.empty()) {
        const std::wstring mark = L"● " + state;
        SIZE size{};
        const HGDIOBJ previous = SelectObject(d.hDC, font);
        GetTextExtentPoint32W(d.hDC, mark.c_str(), static_cast<int>(mark.size()), &size);
        SelectObject(d.hDC, previous);
        const COLORREF color = item.state == devices_core::State::Connected ? RGB(60, 179, 113)
                               : problem ? RGB(218, 88, 88)
                                         : t.muted;
        c.text({x, r.top + px(21), right, r.top + px(39)}, mark.c_str(), font, color, flags);
        x += size.cx;
        if (!detail.empty())
            detail = L" · " + detail;
    }
    if (!detail.empty() && x < right)
        c.text({x, r.top + px(21), right, r.top + px(39)}, detail.c_str(), font, t.muted, flags);
    chevron(d.hDC, r, dpi, t.muted, r.right - px(20), r.top + px(item_h / 2), expanded);

    const auto data = expanded ? card_metadata(item) : decltype(card_metadata(item)){};
    if (!data.empty()) {
        const RECT card{r.left + px(46), r.top + px(item_h), r.right - px(8),
                        r.top + px(item_h + 8) + static_cast<int>(data.size()) * px(line_h)};
        gdi_engine::paint_rounded_frame(d.hDC, card, px(8), t.surface, t.surface, t.border);
        for (size_t i = 0; i < data.size(); ++i) {
            const int top = card.top + px(4) + static_cast<int>(i) * px(line_h);
            const bool copy = copyable(data[i].first);
            c.text({card.left + px(10), top, card.left + px(124), top + px(line_h)}, data[i].first.c_str(), font,
                   t.muted, flags);
            c.text({card.left + px(128), top, card.right - px(copy ? 32 : 10), top + px(line_h)},
                   data[i].second.c_str(), font, t.text, flags | DT_RIGHT);
            if (copy) {
                const bool done = static_cast<int>(i) == copied_line;
                gdi_engine::draw(d.hDC, card.right - px(17), top + px(line_h / 2), px(13),
                                 done ? gdi_engine::Glyph::Success : gdi_engine::Glyph::Copy,
                                 done ? t.accent : t.muted, t.surface);
            }
        }
    }
    focus();
}
} // namespace devices_panel
