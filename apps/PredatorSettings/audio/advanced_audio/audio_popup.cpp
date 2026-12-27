#include "audio/advanced_audio.hpp"

namespace advanced_audio {

gdi_engine::SliderRowLayout Popup::row_layout(int i) const noexcept {
    return gdi_engine::slider_row_layout({static_cast<int>(bounds.left),
                                          static_cast<int>(bounds.top) + px(130 + i * 56),
                                          static_cast<int>(bounds.right - bounds.left), px(56)},
                                         dpi);
}

void Popup::refresh_spatial() {
    auto &v = data.spatial;
    std::vector<std::wstring> names;
    int selected = -1;
    for (auto &f : v.formats) {
        if (f.id == v.selected)
            selected = static_cast<int>(names.size());
        names.push_back(f.name);
    }
    if (names.empty()) {
        names.push_back(v.status.empty() ? L"Consultando…" : L"No disponible");
        selected = 0;
    }
    if (names != spatial_labels) {
        std::vector<const wchar_t *> items;
        for (auto &name : names)
            items.push_back(name.c_str());
        if (gdi_engine::replace_dropdown_items(spatial, items.data(), static_cast<int>(items.size()),
                                               selected))
            spatial_labels = std::move(names);
    } else if (!pending && SendMessageW(spatial, CB_GETCURSEL, 0, 0) != selected)
        SendMessageW(spatial, CB_SETCURSEL, selected, 0);
    const bool enabled = v.writable && !pending;
    gdi_engine::set_native_enabled(spatial, enabled);
}

void Popup::refresh() {
    refreshing = true;
    auto next = worker.snapshot();
    const int old_mic = data.microphone;
    const bool old_empty = data.sessions.empty(), old_error = data.error;
    const bool same_endpoint = data.visual_endpoint == next.visual_endpoint;
    auto focus = GetFocus();
    std::size_t focused = gdi_engine::no_list_row;
    bool focus_action = false;
    for (int i = 0; i < slots; ++i)
        if (focus == rows[i].slider || focus == rows[i].mute) {
            focused = static_cast<std::size_t>(first + i);
            focus_action = focus == rows[i].mute;
            break;
        }
    gdi_engine::ListReconciliation plan;
    if (!same_endpoint)
        for (auto &row : rows) {
            if (GetCapture() == row.slider)
                ReleaseCapture();
            row.id.clear();
        }
    const bool planned =
        same_endpoint &&
        audio_visual::plan(data.sessions, next.sessions, static_cast<std::size_t>(first), focused, plan);
    if (planned) {
        std::vector<Value> ordered;
        ordered.reserve(next.sessions.size());
        for (auto i : plan.incoming)
            ordered.push_back(std::move(next.sessions[i]));
        next.sessions = std::move(ordered);
    }
    data = std::move(next);
    const bool verified_request = pending && data.spatial_completed == pending;
    const bool completed = pending && (verified_request || data.error);
    if (completed)
        pending = 0;
    refresh_spatial();
    if (GetCapture() == mic && data.microphone >= 0)
        data.microphone = static_cast<int>(SendMessageW(mic, TBM_GETPOS, 0, 0));
    set_position(mic, data.microphone);
    first = scroll.set_range(static_cast<int>(data.sessions.size()), slots);
    if (planned && plan.anchor != gdi_engine::no_list_row)
        first = scroll.set_position(static_cast<int>(plan.anchor));
    else if (!same_endpoint)
        first = scroll.set_position(0);
    show_rows();
    if (old_mic != data.microphone)
        invalidate_mic();
    if (old_empty != data.sessions.empty() || (data.sessions.empty() && old_error != data.error))
        invalidate_row(0);
    if (focused != gdi_engine::no_list_row) {
        HWND target = nullptr;
        if (planned && plan.focus != gdi_engine::no_list_row &&
            plan.focus >= static_cast<std::size_t>(first) &&
            plan.focus < static_cast<std::size_t>(first + slots)) {
            const auto &row = rows[plan.focus - first];
            target = focus_action ? row.mute : row.slider;
        }
        if (target && IsWindowEnabled(target) && IsWindowVisible(target)) {
            if (GetFocus() != target)
                SetFocus(target);
        } else if (!GetFocus() || GetFocus() == window || IsChild(window, GetFocus())) {
            if (IsWindowEnabled(mic))
                SetFocus(mic);
            else if (IsWindowEnabled(spatial))
                SetFocus(spatial);
            else
                SetFocus(window);
        }
    }
    refreshing = false;
    if (completed && (!verified_request || !data.spatial_error.empty())) {
        const auto error = data.spatial_error.empty()
                               ? std::wstring(L"No se pudo confirmar el sonido espacial")
                               : data.spatial_error;
        gdi_engine::DialogConfig dialog;
        dialog.title = L"Sonido espacial";
        dialog.message = error.c_str();
        dialog.kind = gdi_engine::DialogKind::Error;
        gdi_engine::show_dialog(window, dialog);
    }
}

void Popup::show_rows() {
    first = scroll.position();
    for (int i = 0; i < slots; ++i) {
        auto &row = rows[i];
        int n = first + i;
        const bool show = n < static_cast<int>(data.sessions.size());
        bool changed = row.visible != show;
        row.visible = show;
        if (!show) {
            if (GetCapture() == row.slider)
                ReleaseCapture();
            gdi_engine::set_native_visible(row.slider, false);
            gdi_engine::set_native_visible(row.mute, false);
            row.id.clear();
            if (changed)
                invalidate_row(i);
            continue;
        }
        auto &v = data.sessions[n];
        if ((row.id != v.id || v.stale || pending) && GetCapture() == row.slider)
            ReleaseCapture();
        if (row.id == v.id && GetCapture() == row.slider && v.volume >= 0)
            v.volume = static_cast<int>(SendMessageW(row.slider, TBM_GETPOS, 0, 0));
        row.id = v.id;
        if (row.path != v.path) {
            row.icon.reset();
            row.path = v.path;
            if (!row.path.empty()) {
                SHFILEINFOW info{};
                if (SHGetFileInfoW(row.path.c_str(), 0, &info, sizeof(info),
                                   SHGFI_ICON | SHGFI_SMALLICON))
                    row.icon.reset(info.hIcon);
            }
            changed = true;
        }
        if (row.name != v.name || row.shown_volume != v.volume) {
            row.name = v.name;
            row.shown_volume = v.volume;
            changed = true;
        }
        const bool writable = !v.stale && !pending;
        set_position(row.slider, v.volume, writable);
        gdi_engine::set_native_enabled(row.mute, writable);
        if (row.shown_mute != static_cast<int>(v.muted)) {
            row.shown_mute = v.muted;
            gdi_engine::ActionPresentation p;
            p.show_text = false;
            p.custom_glyph = v.muted ? gdi_engine::Glyph::VolumeMute : gdi_engine::Glyph::Volume;
            p.selected = v.muted;
            gdi_engine::set_action_presentation(row.mute, p);
            gdi_engine::set_native_text(row.mute, v.muted ? L"Activar sonido" : L"Silenciar");
        }
        gdi_engine::set_native_visible(row.slider, true);
        gdi_engine::set_native_visible(row.mute, true);
        if (changed)
            invalidate_row(i);
    }
}

bool Popup::init(HWND h, RECT r, unsigned dpi, void *p) noexcept {
    auto &s = *static_cast<Popup *>(p);
    try {
        s.window = h;
        s.bounds = r;
        s.dpi = dpi;
        s.worker.attach(h);
        auto x = r.left, w = r.right - r.left, y = r.top;
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        if (w < px(230) || r.bottom - y < px(186))
            return false;
        s.mic = gdi_engine::create_slider(h, 1, 0, 100, 0);
        s.spatial = gdi_engine::create_rounded_dropdown(h, 2, gdi_engine::theme_for_window(h));
        if (!s.mic || !s.spatial)
            return false;
        gdi_engine::place(s.mic, x + px(5), y + px(44), w - px(64), px(26));
        gdi_engine::place(s.spatial, x + px(105), y + px(76), w - px(105), px(30));
        SendMessageW(s.spatial, WM_SETFONT, reinterpret_cast<WPARAM>(s.font), TRUE);
        s.slots = (std::clamp)(int((r.bottom - y - px(130)) / px(56)), 1, 6);
        for (int i = 0; i < s.slots; ++i) {
            auto &row = s.rows[i];
            gdi_engine::ActionPresentation pr;
            pr.show_text = false;
            pr.custom_glyph = gdi_engine::Glyph::Volume;
            auto controls =
                gdi_engine::create_slider_row(h, 100 + i, 0, 100, 0, 200 + i, L"Silenciar", pr);
            row.slider = controls.slider;
            row.mute = controls.action;
            if (!row.slider || !row.mute || !gdi_engine::layout_slider_row(h, controls, s.row_layout(i)))
                return false;
        }

        if (!s.scroll.create(h, 3, gdi_engine::Axis::Vertical, gdi_engine::theme_for_window(h)))
            return false;
        s.scroll.place(r.right - px(14), y + px(130), s.slots * px(56), dpi);
        s.refresh();
        return true;
    } catch (...) {
        return false;
    }
}

void Popup::destroy(HWND, void *p) noexcept {
    auto &s = *static_cast<Popup *>(p);
    s.worker.detach();
    s.scroll.destroy();
    s.window = nullptr;
}

void Popup::paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
    auto &s = *static_cast<Popup *>(p);
    gdi_engine::DrawContext c(dc, dpi, t);
    auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
    const int y = s.bounds.top, x = s.bounds.left, right = s.bounds.right;
    auto text = [&](const wchar_t *t0, RECT r0, UINT flags = DT_LEFT) {
        c.text(r0, t0, s.font, t.text,
               flags | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    text(L"Audio avanzado", {x, y, right, y + px(22)}, DT_CENTER);
    text(L"Volumen del micrófono", {x, y + px(22), right, y + px(44)});
    wchar_t number[24]{};
    if (s.data.microphone >= 0)
        swprintf_s(number, L"%d %%", s.data.microphone);
    else
        wcscpy_s(number, L"—");
    text(number, {right - px(53), y + px(44), right, y + px(70)}, DT_CENTER);
    text(L"Sonido espacial", {x, y + px(76), x + px(101), y + px(106)});
    text(L"Mezclador por aplicación", {x, y + px(108), right, y + px(130)});
    if (s.data.sessions.empty()) {
        text(s.data.error ? L"Audio no disponible" : L"No hay sesiones de audio",
             {x, y + px(130), right, y + px(158)}, DT_CENTER);
        return;
    }
    for (int i = 0; i < s.slots && s.first + i < static_cast<int>(s.data.sessions.size()); ++i) {
        auto &a = s.data.sessions[s.first + i];
        if (a.volume >= 0)
            swprintf_s(number, L"%d %%", a.volume);
        else
            wcscpy_s(number, L"—");
        auto row_theme = t;
        row_theme.background = t.surface;
        gdi_engine::paint_slider_row(dc, s.row_layout(i), dpi, row_theme, s.font, a.name.c_str(), number,
                                     s.rows[i].icon.get(), gdi_engine::Glyph::Activity);
    }
}

bool Popup::message(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT &result, void *p) noexcept {
    auto &s = *static_cast<Popup *>(p);
    try {
        if (m == update_message) {
            s.refresh();
            result = 0;
            return true;
        }
        if (m == WM_HSCROLL && !s.refreshing) {
            if (LOWORD(w) == TB_ENDTRACK) {
                result = 0;
                return true;
            }
            auto c = reinterpret_cast<HWND>(l);
            int n = static_cast<int>(SendMessageW(c, TBM_GETPOS, 0, 0));
            if (c == s.mic) {
                s.data.microphone = n;
                s.worker.command({L"", n, false});
                s.invalidate_mic();
            } else
                for (int i = 0; i < s.slots; ++i)
                    if (c == s.rows[i].slider && !s.rows[i].id.empty()) {
                        auto a = s.first + i;
                        if (!s.pending && a < static_cast<int>(s.data.sessions.size()) &&
                            !s.data.sessions[a].stale) {
                            s.data.sessions[a].volume = n;
                            s.worker.command({s.rows[i].id, n, false});
                            s.rows[i].shown_volume = n;
                            s.invalidate_row(i);
                        }
                        break;
                    }
            result = 0;
            return true;
        }
        if (m == WM_NOTIFY) {
            auto n = reinterpret_cast<NMHDR *>(l);
            if (n && n->hwndFrom == s.scroll.hwnd() && n->code == gdi_engine::GDI_ENGINE_SCROLL_CHANGED) {
                s.show_rows();
                result = 0;
                return true;
            }
        }
        if (m == WM_MOUSEWHEEL) {
            s.scroll.wheel(GET_WHEEL_DELTA_WPARAM(w));
            result = 0;
            return true;
        }
        if (m == WM_COMMAND && LOWORD(w) == 2 && HIWORD(w) == CBN_SELCHANGE) {
            auto n = SendMessageW(s.spatial, CB_GETCURSEL, 0, 0);
            auto &v = s.data.spatial;
            if (!s.refreshing && !s.pending && v.writable && n >= 0 &&
                static_cast<std::size_t>(n) < v.formats.size() && v.formats[n].id != v.selected) {
                s.pending = ++s.spatial_request;
                s.worker.command({v.endpoint, 0, false, s.pending, v.formats[n].id});
                gdi_engine::set_native_enabled(s.spatial, false);
                s.show_rows();
            }
            result = 0;
            return true;
        }
        if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
            int i = LOWORD(w) - 200;
            if (i >= 0 && i < s.slots && s.first + i < static_cast<int>(s.data.sessions.size())) {
                auto &a = s.data.sessions[s.first + i];
                if (!s.pending && !a.stale)
                    s.worker.command({a.id, a.muted ? 0 : 1, true});
                result = 0;
                return true;
            }
        }
    } catch (...) {
        return false;
    }
    return false;
}

void show(HWND anchor, HFONT font) {
    Popup p(font);
    gdi_engine::PopupPanelConfig c;
    c.title = L"Audio avanzado";
    c.width = 350;
    c.height = 140 + 56 * (std::clamp)(static_cast<int>(p.data.sessions.size()), 2, 6);
    c.context = &p;
    c.initialize = Popup::init;
    c.destroy = Popup::destroy;
    c.paint = Popup::paint;
    c.message = Popup::message;
    gdi_engine::show_popup_panel(anchor, c);
}
}
