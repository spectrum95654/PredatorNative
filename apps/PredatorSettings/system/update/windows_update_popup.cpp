#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "windows_update_popup.hpp"

#include "predator/windows/update/update_model.hpp"
#include "predator/windows/update/wua/update_agent.hpp"

#include <GDIAction.hpp>
#include <GDIControls.hpp>
#include <GDIList.hpp>
#include <GDINativeHost.hpp>
#include <GDIPopup.hpp>
#include <GDITheme.hpp>
#include <GDIUI.hpp>

#include <algorithm>
#include <atomic>
#include <cwctype>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace windows_update_popup {
namespace {

using predator::windows_update::Update;
using predator::windows_update::Result;

constexpr UINT completed_message = WM_APP + 321;
constexpr int id_search = 1;
constexpr int id_refresh = 2;
constexpr int id_all = 3;
constexpr int id_available = 4;
constexpr int id_hidden = 5;
constexpr int id_select_all = 6;
constexpr int id_hide = 7;
constexpr int id_restore = 8;

struct Panel {
    HWND window{};
    HWND search{};
    HWND refresh{};
    HWND tabs[3]{};
    HWND select_all{};
    HWND list{};
    HWND details{};
    HWND status{};
    HWND hide{};
    HWND restore{};
    HFONT font{};
    HBRUSH list_brush{};
    COLORREF list_paper = RGB(255, 255, 255), list_text = RGB(30, 30, 30);
    gdi_engine::Theme list_theme{};
    unsigned dpi = 96;
    RECT area{};
    std::vector<Update> rows;
    std::vector<std::size_t> visible;
    std::thread worker;
    std::atomic_bool cancel{false};
    std::atomic_bool closing{false};
    std::mutex result_mutex;
    Result pending;
    bool pending_ready = false;
    bool busy = false;
    bool searching = false;
    int mode = 0;
};

int px(const Panel &p, int value) {
    return gdi_engine::scale(value, p.dpi);
}

void update_list_theme(Panel &p) {
    if (!p.window)
        return;
    const auto theme = gdi_engine::theme_for_window(p.window);
    p.list_theme = theme;
    p.list_paper = theme.surface;
    p.list_text = theme.text;
    if (p.list_brush)
        DeleteObject(p.list_brush);
    p.list_brush = CreateSolidBrush(p.list_paper);
}

HWND create_control(Panel &p, const wchar_t *cls, const wchar_t *label, DWORD style,
                    int x, int y, int width, int height, int id, DWORD ex = 0) {
    HWND control = CreateWindowExW(
        ex, cls, label, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style,
        p.area.left + px(p, x), p.area.top + px(p, y), px(p, width), px(p, height),
        p.window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
    if (!control)
        return nullptr;
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(p.font), TRUE);
    gdi_engine::attach_native_control(control, cls, style);
    return control;
}

HWND create_button(Panel &p, int id, const wchar_t *label, gdi_engine::Glyph glyph, int x,
                   int y, int width, int height) {
    gdi_engine::ActionPresentation look;
    look.custom_glyph = glyph;
    look.show_text = true;
    look.layout.icon_size = 16;
    look.layout.padding = 6;
    HWND button = gdi_engine::create_action_button(p.window, id, label, look);
    if (!button)
        return nullptr;
    SetWindowPos(button, nullptr, p.area.left + px(p, x), p.area.top + px(p, y),
                 px(p, width), px(p, height), SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(p.font), TRUE);
    return button;
}

void set_button_state(HWND button, const wchar_t *label, bool selected, gdi_engine::Glyph glyph) {
    if (!button)
        return;
    gdi_engine::ActionPresentation look;
    look.selected = selected;
    look.custom_glyph = glyph;
    look.show_text = true;
    look.layout.icon_size = 15;
    look.layout.padding = 5;
    SetWindowTextW(button, label);
    gdi_engine::set_action_presentation(button, look);
}

std::wstring control_text(HWND control) {
    const int length = GetWindowTextLengthW(control);
    if (length <= 0 || length > 512)
        return {};
    std::wstring value(static_cast<std::size_t>(length) + 1, L'\0');
    GetWindowTextW(control, value.data(), length + 1);
    value.resize(static_cast<std::size_t>(length));
    return value;
}

bool contains_ci(const std::wstring &text, const std::wstring &query) {
    if (query.empty())
        return true;
    if (text.empty())
        return false;
    return std::search(text.begin(), text.end(), query.begin(), query.end(),
                       [](wchar_t a, wchar_t b) {
                           return std::towlower(a) == std::towlower(b);
                       }) != text.end();
}

std::wstring size_text(const Update &update) {
    if (!update.bytes)
        return L"Tamaño no informado";
    wchar_t value[64]{};
    if (update.bytes >= 1024ull * 1024ull)
        swprintf_s(value, _countof(value), L"%.1f MB", static_cast<double>(update.bytes) / 1048576.0);
    else
        swprintf_s(value, _countof(value), L"%.0f KB", static_cast<double>(update.bytes) / 1024.0);
    return value;
}

gdi_engine::ListRowView make_list_row(const Update &update, bool checked,
                                       std::wstring &subtitle, std::wstring &description,
                                       std::wstring &size, std::wstring &status) {
    subtitle = update.kb.empty() ? std::wstring(L"Sin KB asociada")
                                : std::wstring(L"KB ") + update.kb;
    description = update.category;
    const auto append = [&description](const std::wstring &value) {
        if (value.empty())
            return;
        if (!description.empty())
            description += L"  ·  ";
        description += value;
    };
    append(update.manufacturer);
    append(update.model);
    size = size_text(update);
    status = update.mandatory ? L"Obligatoria" : update.hidden ? L"Oculta" : L"Disponible";
    return {update.title.c_str(), subtitle.c_str(), description.c_str(), size.c_str(),
            status.c_str(), checked, false, !update.hidden, false};
}

std::wstring details_text(const Update &update) {
    auto value_or_dash = [](const std::wstring &value) {
        return value.empty() ? std::wstring(L"—") : value;
    };
    std::wstring value = update.title;
    value += L"\r\nEstado: ";
    value += update.hidden ? L"Oculta" : L"Disponible";
    value += update.mandatory ? L"  ·  Obligatoria" : L"";
    value += L"  ·  " + update.category + L"\r\n";
    value += L"KB: " + value_or_dash(update.kb);
    value += L"  ·  Tamaño: " + size_text(update);
    value += L"  ·  Revisión: " + std::to_wstring(update.revision) + L"\r\n";
    value += L"Fabricante: " + value_or_dash(update.manufacturer);
    value += L"  ·  Proveedor: " + value_or_dash(update.provider) + L"\r\n";
    value += L"Modelo: " + value_or_dash(update.model);
    value += L"  ·  Fecha: " + value_or_dash(update.date) + L"\r\n";
    value += L"Hardware ID: " + value_or_dash(update.hardware_id) + L"\r\n";
    value += L"Instalada: " + value_or_dash(update.installed);
    value += L"  ·  Descargada: " + value_or_dash(update.downloaded);
    value += L"  ·  Reinicio: " + value_or_dash(update.reboot) + L"\r\n";
    value += L"Licencia aceptada: " + value_or_dash(update.license);
    value += L"  ·  Selección automática: " + value_or_dash(update.auto_select);
    value += L"  ·  Desinstalable: " + value_or_dash(update.uninstallable) + L"\r\n";
    value += L"Update ID: " + update.id;
    if (!update.files.empty())
        value += L"\r\nArchivos: " + update.files;
    if (!update.urls.empty())
        value += L"\r\nURL: " + update.urls;
    if (!update.description.empty())
        value += L"\r\n\r\n" + update.description;
    return value;
}

std::size_t selected_row(Panel &p) {
    const LRESULT selected = SendMessageW(p.list, LB_GETCURSEL, 0, 0);
    if (selected == LB_ERR)
        return static_cast<std::size_t>(-1);
    const LRESULT data = SendMessageW(p.list, LB_GETITEMDATA, static_cast<WPARAM>(selected), 0);
    return data == LB_ERR ? static_cast<std::size_t>(-1) : static_cast<std::size_t>(data);
}

std::vector<Update> selected_updates(Panel &p, bool desired_hidden) {
    std::vector<Update> targets;
    const LRESULT count = SendMessageW(p.list, LB_GETSELCOUNT, 0, 0);
    if (count <= 0 || count > static_cast<LRESULT>(p.visible.size()))
        return targets;
    std::vector<int> selected(static_cast<std::size_t>(count));
    const LRESULT obtained = SendMessageW(p.list, LB_GETSELITEMS, static_cast<WPARAM>(count),
                                           reinterpret_cast<LPARAM>(selected.data()));
    if (obtained <= 0)
        return targets;
    targets.reserve(static_cast<std::size_t>(obtained));
    for (int item : selected) {
        const LRESULT data = SendMessageW(p.list, LB_GETITEMDATA, static_cast<WPARAM>(item), 0);
        if (data == LB_ERR)
            continue;
        const auto index = static_cast<std::size_t>(data);
        if (index >= p.rows.size())
            continue;
        const auto &update = p.rows[index];
        if (update.hidden == desired_hidden)
            continue;
        // Mandatory updates are intentionally never offered for hiding.
        if (desired_hidden && update.mandatory)
            continue;
        targets.push_back(update);
    }
    return targets;
}

void update_action_buttons(Panel &p) {
    const bool can_change = !p.busy;
    const auto hide_targets = selected_updates(p, true);
    const auto restore_targets = selected_updates(p, false);
    EnableWindow(p.hide, can_change && !hide_targets.empty());
    EnableWindow(p.restore, can_change && !restore_targets.empty());
}

void update_details(Panel &p) {
    const auto index = selected_row(p);
    if (index == static_cast<std::size_t>(-1) || index >= p.rows.size()) {
        SetWindowTextW(p.details, L"Selecciona una actualización para consultar sus propiedades y detalles.");
    } else {
        const auto details = details_text(p.rows[index]);
        SetWindowTextW(p.details, details.c_str());
    }
    update_action_buttons(p);
}

void update_tabs(Panel &p) {
    std::size_t hidden = 0;
    for (const auto &row : p.rows)
        hidden += row.hidden ? 1u : 0u;
    const std::size_t total = p.rows.size();
    const std::size_t available = total - hidden;
    const auto all = L"Todas (" + std::to_wstring(total) + L")";
    const auto shown = L"Disponibles (" + std::to_wstring(available) + L")";
    const auto hidden_text = L"Ocultas (" + std::to_wstring(hidden) + L")";
    set_button_state(p.tabs[0], all.c_str(), p.mode == 0, gdi_engine::Glyph::Package);
    set_button_state(p.tabs[1], shown.c_str(), p.mode == 1, gdi_engine::Glyph::PackageCheck);
    set_button_state(p.tabs[2], hidden_text.c_str(), p.mode == 2, gdi_engine::Glyph::Shield);
}

void rebuild_list(Panel &p) {
    const auto previous_index = selected_row(p);
    std::wstring previous_id;
    if (previous_index < p.rows.size())
        previous_id = p.rows[previous_index].id;

    const auto query = control_text(p.search);
    p.visible.clear();
    SendMessageW(p.list, LB_RESETCONTENT, 0, 0);
    for (std::size_t i = 0; i < p.rows.size(); ++i) {
        const auto &row = p.rows[i];
        if (p.mode == 1 && row.hidden)
            continue;
        if (p.mode == 2 && !row.hidden)
            continue;
        const auto text = row.title + L" " + row.kb + L" " + row.manufacturer + L" " +
                          row.provider + L" " + row.model + L" " + row.id;
        if (!contains_ci(text, query))
            continue;
        const LRESULT item = SendMessageW(p.list, LB_ADDSTRING, 0, static_cast<LPARAM>(i));
        if (item == LB_ERR || item == LB_ERRSPACE)
            continue;
        p.visible.push_back(i);
        if (!previous_id.empty() && row.id == previous_id) {
            SendMessageW(p.list, LB_SETSEL, TRUE, item);
            SendMessageW(p.list, LB_SETCARETINDEX, static_cast<WPARAM>(item), FALSE);
        }
    }

    update_tabs(p);
    update_details(p);
    InvalidateRect(p.list, nullptr, FALSE);
}

void set_status(Panel &p, const std::wstring &value) {
    SetWindowTextW(p.status, value.c_str());
}

void start_work(Panel &p, std::vector<Update> targets = {}, bool desired_hidden = false) {
    if (p.busy || p.closing.load(std::memory_order_acquire))
        return;
    if (p.worker.joinable())
        p.worker.join();

    p.cancel.store(false, std::memory_order_release);
    const bool is_search = targets.empty();
    try {
        p.worker = std::thread([&p, targets = std::move(targets), desired_hidden]() mutable {
            Result result = predator::windows_update::wua::run(targets, desired_hidden, p.cancel);
            {
                std::lock_guard<std::mutex> lock(p.result_mutex);
                p.pending = std::move(result);
                p.pending_ready = true;
            }
            if (!p.closing.load(std::memory_order_acquire) && p.window)
                PostMessageW(p.window, completed_message, 0, 0);
        });
    } catch (...) {
        p.busy = false;
        p.searching = false;
        set_status(p, L"No se pudo iniciar la operación de Windows Update.");
        update_action_buttons(p);
        return;
    }
    p.busy = true;
    p.searching = is_search;
    EnableWindow(p.refresh, p.searching);
    set_button_state(p.refresh, p.searching ? L"Cancelar" : L"Actualizando",
                     false, gdi_engine::Glyph::Refresh);
    update_action_buttons(p);
    set_status(p, p.searching ? L"Consultando Windows Update…"
                              : desired_hidden ? L"Ocultando actualizaciones…"
                                               : L"Restaurando actualizaciones…");
}

void complete_work(Panel &p) {
    if (p.worker.joinable())
        p.worker.join();
    Result result;
    {
        std::lock_guard<std::mutex> lock(p.result_mutex);
        if (p.pending_ready) {
            result = std::move(p.pending);
            p.pending = {};
            p.pending_ready = false;
        }
    }
    p.busy = false;
    p.searching = false;
    EnableWindow(p.refresh, TRUE);
    set_button_state(p.refresh, L"Buscar", false, gdi_engine::Glyph::Refresh);
    if (result.valid) {
        p.rows = std::move(result.rows);
        rebuild_list(p);
    } else {
        update_action_buttons(p);
    }
    set_status(p, result.status.empty() ? L"No se recibió un resultado de Windows Update."
                                        : result.status);
}

void select_all(Panel &p) {
    const LRESULT count = SendMessageW(p.list, LB_GETCOUNT, 0, 0);
    for (LRESULT i = 0; i < count; ++i)
        SendMessageW(p.list, LB_SETSEL, TRUE, i);
    update_details(p);
}

void destroy(HWND, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    p.closing.store(true, std::memory_order_release);
    p.cancel.store(true, std::memory_order_release);
    if (p.worker.joinable())
        p.worker.join();
    if (p.list_brush) {
        DeleteObject(p.list_brush);
        p.list_brush = nullptr;
    }
    p.window = nullptr;
}

bool initialize(HWND h, RECT area, unsigned dpi, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        p.window = h;
        p.area = area;
        p.dpi = dpi;
        update_list_theme(p);

        // Create the search field first so the popup opens with a useful focus target.
        p.search = create_control(p, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP,
                                  0, 0, 380, 30, id_search, WS_EX_CLIENTEDGE);
        p.refresh = create_button(p, id_refresh, L"Buscar", gdi_engine::Glyph::Refresh,
                                  388, 0, 132, 30);
        p.tabs[0] = create_button(p, id_all, L"Todas (0)", gdi_engine::Glyph::Package,
                                  0, 38, 124, 30);
        p.tabs[1] = create_button(p, id_available, L"Disponibles (0)",
                                  gdi_engine::Glyph::PackageCheck, 130, 38, 142, 30);
        p.tabs[2] = create_button(p, id_hidden, L"Ocultas (0)", gdi_engine::Glyph::Shield,
                                  278, 38, 124, 30);
        p.select_all = create_button(p, id_select_all, L"Seleccionar todo",
                                     gdi_engine::Glyph::List, 408, 38, 112, 30);
        p.list = create_control(p, L"LISTBOX", L"",
                                LBS_OWNERDRAWVARIABLE | LBS_EXTENDEDSEL | LBS_NOTIFY |
                                    LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP,
                                0, 78, 520, 236, 20);
        p.details = create_control(p, L"EDIT", L"Selecciona una actualización para consultar sus propiedades y detalles.",
                                   ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL | WS_TABSTOP,
                                   0, 322, 520, 126, 21, WS_EX_CLIENTEDGE);
        p.status = create_control(p, L"STATIC", L"Preparando consulta…",
                                  SS_LEFT | SS_NOPREFIX, 0, 456, 520, 40, 22);
        p.hide = create_button(p, id_hide, L"Ocultar seleccionadas",
                               gdi_engine::Glyph::Lock, 0, 504, 254, 32);
        p.restore = create_button(p, id_restore, L"Restaurar seleccionadas",
                                  gdi_engine::Glyph::Shield, 266, 504, 254, 32);

        if (!p.search || !p.refresh || !p.tabs[0] || !p.tabs[1] || !p.tabs[2] ||
            !p.select_all || !p.list || !p.details || !p.status || !p.hide || !p.restore)
            return false;

        gdi_engine::set_gdi_engine_tooltip(p.search, L"Buscar por nombre, KB o fabricante");
        set_button_state(p.tabs[0], L"Todas (0)", true, gdi_engine::Glyph::Package);
        set_button_state(p.tabs[1], L"Disponibles (0)", false, gdi_engine::Glyph::PackageCheck);
        set_button_state(p.tabs[2], L"Ocultas (0)", false, gdi_engine::Glyph::Shield);
        EnableWindow(p.hide, FALSE);
        EnableWindow(p.restore, FALSE);
        start_work(p);
        return true;
    } catch (...) {
        return false;
    }
}

bool message(HWND, UINT msg, WPARAM w, LPARAM l, LRESULT &out, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        if (msg == gdi_engine::gdi_engine_theme_changed()) {
            update_list_theme(p);
            if (p.list)
                InvalidateRect(p.list, nullptr, FALSE);
            return false;
        }

        if (msg == WM_MEASUREITEM) {
            auto *item = reinterpret_cast<MEASUREITEMSTRUCT *>(l);
            if (item && item->CtlType == ODT_LISTBOX && item->CtlID == 20) {
                RECT client{};
                GetClientRect(p.list, &client);
                const auto index = static_cast<std::size_t>(item->itemData);
                int height = px(p, 54);
                HDC dc = GetDC(p.list);
                if (dc && index < p.rows.size()) {
                    std::wstring subtitle, description, size, status;
                    const auto row = make_list_row(p.rows[index], false, subtitle, description, size, status);
                    height = gdi_engine::measure_list_row(dc, p.font,
                        std::max(1, static_cast<int>(client.right - client.left)), p.dpi, row);
                }
                if (dc)
                    ReleaseDC(p.list, dc);
                item->itemHeight = static_cast<UINT>(std::max(1, height));
                out = TRUE;
                return true;
            }
        }

        if (msg == WM_DRAWITEM) {
            auto *item = reinterpret_cast<DRAWITEMSTRUCT *>(l);
            if (item && item->CtlType == ODT_LISTBOX && item->CtlID == 20) {
                const auto index = static_cast<std::size_t>(item->itemData);
                if (index < p.rows.size()) {
                    std::wstring subtitle, description, size, status;
                    const bool checked = (item->itemState & ODS_SELECTED) != 0;
                    const auto row = make_list_row(p.rows[index], checked, subtitle, description, size, status);
                    gdi_engine::paint_list_row(item->hDC, item->rcItem, p.dpi, p.font, p.list_theme, row);
                    if (item->itemState & ODS_FOCUS)
                        DrawFocusRect(item->hDC, &item->rcItem);
                } else {
                    FillRect(item->hDC, &item->rcItem,
                             p.list_brush ? p.list_brush : GetSysColorBrush(COLOR_WINDOW));
                }
                out = TRUE;
                return true;
            }
        }

        if (msg == WM_CTLCOLORSTATIC && reinterpret_cast<HWND>(l) == p.status) {
            const auto dc = reinterpret_cast<HDC>(w);
            SetTextColor(dc, p.list_text);
            SetBkColor(dc, p.list_paper);
            SetBkMode(dc, TRANSPARENT);
            out = reinterpret_cast<LRESULT>(p.list_brush ? p.list_brush : GetSysColorBrush(COLOR_WINDOW));
            return true;
        }

        if (msg == completed_message) {
            complete_work(p);
            out = 0;
            return true;
        }

        if (msg != WM_COMMAND)
            return false;

        const int id = LOWORD(w);
        const int code = HIWORD(w);
        const HWND source = reinterpret_cast<HWND>(l);

        if (id == id_refresh && code == BN_CLICKED && source == p.refresh) {
            if (p.busy && p.searching) {
                p.cancel.store(true, std::memory_order_release);
                EnableWindow(p.refresh, FALSE);
                set_status(p, L"Cancelando consulta…");
            } else if (!p.busy) {
                start_work(p);
            }
            out = 0;
            return true;
        }

        if (code == BN_CLICKED && !p.busy) {
            if (id == id_all && source == p.tabs[0])
                p.mode = 0;
            else if (id == id_available && source == p.tabs[1])
                p.mode = 1;
            else if (id == id_hidden && source == p.tabs[2])
                p.mode = 2;
            else if (id == id_select_all && source == p.select_all) {
                select_all(p);
                out = 0;
                return true;
            } else if (id == id_hide && source == p.hide) {
                auto targets = selected_updates(p, true);
                if (targets.empty()) {
                    set_status(p, L"No hay actualizaciones seleccionadas que se puedan ocultar. Las obligatorias están protegidas.");
                } else {
                    start_work(p, std::move(targets), true);
                }
                out = 0;
                return true;
            } else if (id == id_restore && source == p.restore) {
                auto targets = selected_updates(p, false);
                if (targets.empty()) {
                    set_status(p, L"No hay actualizaciones ocultas seleccionadas para restaurar.");
                } else {
                    start_work(p, std::move(targets), false);
                }
                out = 0;
                return true;
            } else
                return false;

            rebuild_list(p);
            out = 0;
            return true;
        }

        if (id == id_search && code == EN_CHANGE && source == p.search) {
            rebuild_list(p);
            out = 0;
            return true;
        }

        if (id == 20 && code == LBN_SELCHANGE && source == p.list) {
            update_details(p);
            InvalidateRect(p.list, nullptr, FALSE);
            out = 0;
            return true;
        }

        return false;
    } catch (...) {
        set_status(p, L"No se pudo actualizar el panel de Windows Update.");
        out = 0;
        return true;
    }
}


} // namespace

void show(HWND anchor, HFONT font) {
    if (!anchor || !IsWindow(anchor))
        return;
    Panel state;
    state.font = font;

    gdi_engine::PopupPanelConfig config;
    config.title = L"Windows Update Hide";
    config.width = 560;
    config.height = 570;
    config.right_align = true;
    config.prefer_above = false;
    config.context = &state;
    config.initialize = initialize;
    config.destroy = destroy;
    config.message = message;
    gdi_engine::show_popup_panel(anchor, config);
}

} // namespace windows_update_popup
