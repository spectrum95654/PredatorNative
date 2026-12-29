#include "../../devices_panel.hpp"

namespace devices_panel {

void Panel::draw(const DRAWITEMSTRUCT &d) const {
    const size_t index = d.CtlID - 1000;
    if (index >= rows.size() || rows[index].item < 0)
        return;
    const Row row = rows[index];
    const Item &item = groups[row.group].items[row.item];
    const auto t = gdi_engine::theme_for_window(window);
    auto px = [this](int n) { return gdi_engine::scale(n, dpi); };
    const RECT r = d.rcItem;
    gdi_engine::fill(d.hDC, r, t.surface);
    auto icon = groups[row.group].icon;
    if (item.title.find(L"Mouse") != std::wstring::npos || item.title.find(L"mouse") != std::wstring::npos)
        icon = gdi_engine::Glyph::Mouse;
    else if (row.group == 4)
        icon = begins(item.detail, L"Entrada") ? gdi_engine::Glyph::Microphone : gdi_engine::Glyph::Volume;
    else if (row.group == 5 && item.title.find(L"Wi-Fi") != std::wstring::npos)
        icon = gdi_engine::Glyph::Wifi;
    gdi_engine::draw(d.hDC, r.left + px(10), (r.top + r.bottom) / 2, px(16), icon, t.text, t.surface);
    // "COM3 · nombre" ya muestra el puerto a la derecha.
    std::wstring title = item.title;
    if (!item.detail.empty() && title.rfind(item.detail + L" · ", 0) == 0)
        title.erase(0, item.detail.size() + 3);
    SIZE size{};
    const HGDIOBJ previous = SelectObject(d.hDC, font);
    GetTextExtentPoint32W(d.hDC, item.detail.c_str(), static_cast<int>(item.detail.size()), &size);
    SelectObject(d.hDC, previous);
    const int split = r.right - (std::min)(static_cast<int>(size.cx), px(170));
    gdi_engine::DrawContext c(d.hDC, dpi, t);
    constexpr UINT flags = DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
    c.text({r.left + px(28), r.top, split - px(8), r.bottom}, title.c_str(), font, t.text, DT_LEFT | flags);
    c.text({split, r.top, r.right, r.bottom}, item.detail.c_str(), font, t.muted, DT_RIGHT | flags);
}
} // namespace devices_panel
