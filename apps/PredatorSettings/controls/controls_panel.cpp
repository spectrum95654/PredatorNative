#include "controls/controls_panel.hpp"

namespace controls_panel {

BrightnessTarget discover_brightness() {
    BrightnessTarget target;
    using namespace predator;
    const auto items = wmi::query(
        wmi::Lane::Display, wmi::Namespace::Wmi,
        L"SELECT CurrentBrightness, InstanceName, Level FROM WmiMonitorBrightness WHERE Active=TRUE");
    if (items.size() != 1)
        return {};
    const auto value = items.front().number(L"CurrentBrightness");
    if (value > 100)
        return {};
    target.current = static_cast<int>(value);
    target.instance = items.front().text(L"InstanceName");
    if (const auto *levels = items.front().bytes(L"Level"); levels && levels->size() <= 256)
        for (const auto n : *levels)
            if (n <= 100)
                target.levels.push_back(n);
    const auto methods = wmi::query(wmi::Lane::Display, wmi::Namespace::Wmi,
                                    L"SELECT * FROM WmiMonitorBrightnessMethods WHERE Active=TRUE");
    for (const auto &item : methods)
        if (item.text(L"InstanceName") == target.instance) {
            target.path = item.text(L"__PATH");
            if (!target.path.empty())
                return target;
        }
    return {};
}

int write_brightness(const BrightnessTarget &target, unsigned requested) {
    if (target.path.empty() || requested > 100)
        return -1;
    unsigned value = requested;
    int distance = 101;
    for (auto n : target.levels) {
        int d = std::abs(int(n) - int(requested));
        if (d < distance) {
            value = n;
            distance = d;
        }
    }
    const auto out = predator::wmi::invoke(
        predator::wmi::Lane::Display, predator::wmi::Namespace::Wmi, L"WmiMonitorBrightnessMethods",
        target.path, L"WmiSetBrightness",
        {{L"Timeout", uint64_t{0}}, {L"Brightness", static_cast<uint64_t>(value)}},
        predator::wmi::Access::Write);
    if (!out) {
        OutputDebugStringW(L"WmiSetBrightness: missing output\n");
        return -1;
    }
    auto status = out->number(L"ReturnValue");
    if (status != 0) {
        auto message = L"WmiSetBrightness ReturnValue: " + std::to_wstring(status) + L"\n";
        OutputDebugStringW(message.c_str());
        return -1;
    }
    return static_cast<int>(value);
}
}

namespace controls_panel {

std::wstring percent(int n) {
    return n < 0 ? L"—" : std::to_wstring(n) + L" %";
}

std::wstring temp(std::optional<uint16_t> n) {
    return n ? std::to_wstring(*n) + L" °C" : L"—";
}

int Panel::px(int v) const {
    return MulDiv(v, dpi, 96);
}

int Panel::height() const {
    return perf_y + 30 + 2 * gap;
}

HWND Panel::label(const wchar_t *t, int x, int y, int w, int h, DWORD style) {
    return add(gdi_engine::NativeHostKind::Label, t, style, x, y, w, h);
}

HWND Panel::combo(int id, int x, int y, int w) {
    return add(gdi_engine::NativeHostKind::Dropdown, L"", CBS_DROPDOWNLIST | WS_TABSTOP, x, y, w, 30, id);
}

void Panel::set(HWND h, const std::wstring &s) {
    gdi_engine::set_native_text(h, s.c_str());
}

void Panel::append(HWND h, const wchar_t *s) {
    SendMessageW(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
}

int Panel::selected(HWND h) {
    return static_cast<int>(SendMessageW(h, CB_GETCURSEL, 0, 0));
}

void Panel::select(HWND h, int n) {
    SendMessageW(h, CB_SETCURSEL, n, 0);
}

void Panel::slider(HWND h, int n) {
    gdi_engine::sync_native_slider(h, n, n >= 0);
}

void Panel::show_brightness(int value) {
    slider(bright, value);
    set(bright_value, percent(value));
}

void Panel::power_icon(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
    gdi_engine::draw(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, r.right - r.left,
                     gdi_engine::Glyph::Power, ink, paper);
}

int Panel::taskbar_state(APPBARDATA &data) noexcept {
    return data.hWnd ? ((SHAppBarMessage(ABM_GETSTATE, &data) & ABS_AUTOHIDE) ? 1 : 0) : -1;
}

void Panel::refresh_taskbar() {
    auto data = taskbar_data();
    present_taskbar(taskbar_state(data));
}
}
