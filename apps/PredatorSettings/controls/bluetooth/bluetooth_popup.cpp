#include "bluetooth_popup.hpp"
#include "ui/dark_ui.hpp"
#include <GDIPopup.hpp>
#include <setupapi.h>
#include <devpropdef.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <algorithm>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace bluetooth_popup {
namespace {
namespace Enum = ::winrt::Windows::Devices::Enumeration;
namespace Foundation = ::winrt::Windows::Foundation;
using Devices = std::map<::winrt::hstring, Enum::DeviceInformation>;
constexpr UINT changed = WM_APP + 196;
constexpr int scan_id = 1, yes_id = 2, no_id = 3, pair_id = 10, shown = 4;

// Shared with the WinRT callbacks, which run on other threads.
struct State {
    std::mutex lock;
    HWND window{};
    Devices mine, found;
    std::wstring status = L"Disponibles";
    Enum::DevicePairingRequestedEventArgs request{nullptr};
    Foundation::Deferral deferral{nullptr};
    bool busy = false, battery_dirty = true;
    void notify() { // Call with the lock held.
        if (window)
            PostMessageW(window, changed, 0, 0);
    }
};

struct Row {
    std::wstring name;
    bool connected;
    int battery;
};

struct Panel {
    HFONT font{};
    HWND window{}, scan{}, yes{}, no{}, pair[shown]{};
    unsigned dpi = 96;
    RECT area{};
    std::shared_ptr<State> state = std::make_shared<State>();
    Enum::DeviceWatcher paired{nullptr}, nearby{nullptr};
    std::vector<Row> rows;
    std::vector<Enum::DeviceInformation> candidates;
    std::vector<std::pair<::winrt::guid, int>> levels;
    std::wstring status;
};

// Windows publishes the level on the device nodes; join them by container.
std::vector<std::pair<::winrt::guid, int>> battery_levels() {
    static const DEVPROPKEY battery{{0x104EA319, 0x6EE2, 0x4701, {0xBD, 0x47, 0x8D, 0xDB, 0xF4, 0x25, 0xBB, 0xE5}}, 2};
    static const DEVPROPKEY container{{0x8C7ED206, 0x3F8A, 0x4827, {0xB3, 0xAB, 0xAE, 0x9E, 0x1F, 0xAE, 0xFC, 0x6C}}, 2};
    std::vector<std::pair<::winrt::guid, int>> result;
    const HDEVINFO list = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (list == INVALID_HANDLE_VALUE)
        return result;
    SP_DEVINFO_DATA dev{sizeof(dev)};
    for (DWORD i = 0; SetupDiEnumDeviceInfo(list, i, &dev); ++i) {
        DEVPROPTYPE type{};
        BYTE level = 0;
        GUID id{};
        if (SetupDiGetDevicePropertyW(list, &dev, &battery, &type, &level, sizeof(level), nullptr, 0) &&
            level <= 100 &&
            SetupDiGetDevicePropertyW(list, &dev, &container, &type, reinterpret_cast<BYTE *>(&id), sizeof(id),
                                      nullptr, 0))
            result.emplace_back(::winrt::guid(id), level);
    }
    SetupDiDestroyDeviceInfoList(list);
    return result;
}

Enum::DeviceWatcher watch(const std::shared_ptr<State> &state, bool is_paired) {
    std::wstring query = L"(System.Devices.Aep.ProtocolId:=\"{e0cbf06c-cd8b-4647-bb8a-263b43f0f974}\" OR "
                         L"System.Devices.Aep.ProtocolId:=\"{bb7bb05e-5972-42b5-94fc-76eaa7084d49}\") AND "
                         L"System.Devices.Aep.IsPaired:=System.StructuredQueryType.Boolean#";
    query += is_paired ? L"True" : L"False";
    auto properties = ::winrt::single_threaded_vector<::winrt::hstring>(
        {L"System.Devices.Aep.ContainerId", L"System.Devices.Aep.IsConnected"});
    auto watcher = Enum::DeviceInformation::CreateWatcher(::winrt::hstring(query), properties,
                                                          Enum::DeviceInformationKind::AssociationEndpoint);
    const std::weak_ptr<State> weak = state;
    auto edit = [weak, is_paired](auto &&change) {
        if (auto s = weak.lock()) {
            std::lock_guard guard(s->lock);
            change(is_paired ? s->mine : s->found);
            s->battery_dirty = s->battery_dirty || is_paired;
            s->notify();
        }
    };
    watcher.Added([edit](auto const &, Enum::DeviceInformation const &d) {
        edit([&](Devices &m) { m.insert_or_assign(d.Id(), d); });
    });
    watcher.Updated([edit](auto const &, Enum::DeviceInformationUpdate const &u) {
        edit([&](Devices &m) {
            if (auto it = m.find(u.Id()); it != m.end())
                it->second.Update(u);
        });
    });
    watcher.Removed([edit](auto const &, Enum::DeviceInformationUpdate const &u) {
        edit([&](Devices &m) { m.erase(u.Id()); });
    });
    watcher.Start();
    return watcher;
}

void stop(Enum::DeviceWatcher &watcher) {
    if (watcher && (watcher.Status() == Enum::DeviceWatcherStatus::Started ||
                    watcher.Status() == Enum::DeviceWatcherStatus::EnumerationCompleted))
        watcher.Stop();
    watcher = nullptr;
}

void answer(State &s, bool accept) {
    std::lock_guard guard(s.lock);
    if (!s.deferral)
        return;
    if (accept)
        s.request.Accept();
    s.deferral.Complete();
    s.deferral = nullptr;
    s.request = nullptr;
    s.status = L"Emparejando…";
    s.notify();
}

void start_pairing(const std::shared_ptr<State> &state, const Enum::DeviceInformation &device) {
    {
        std::lock_guard guard(state->lock);
        state->busy = true;
        state->status = L"Emparejando…";
        state->notify();
    }
    const std::weak_ptr<State> weak = state;
    auto custom = device.Pairing().Custom();
    const auto token = custom.PairingRequested(
        [weak](auto const &, Enum::DevicePairingRequestedEventArgs const &args) {
            auto s = weak.lock();
            if (!s)
                return;
            std::lock_guard guard(s->lock);
            const std::wstring pin = args.PairingKind() == Enum::DevicePairingKinds::ConfirmOnly
                                         ? L""
                                         : std::wstring(args.Pin().c_str());
            if (args.PairingKind() == Enum::DevicePairingKinds::ConfirmPinMatch) {
                if (!s->window)
                    return;
                s->request = args;
                s->deferral = args.GetDeferral();
                s->status = L"¿Coincide el PIN " + pin + L"?";
            } else {
                args.Accept();
                if (!pin.empty())
                    s->status = L"Escribe " + pin + L" en el dispositivo y pulsa Intro";
            }
            s->notify();
        });
    custom
        .PairAsync(Enum::DevicePairingKinds::ConfirmOnly | Enum::DevicePairingKinds::DisplayPin |
                   Enum::DevicePairingKinds::ConfirmPinMatch)
        .Completed([weak, custom, token](auto const &operation, Foundation::AsyncStatus status) {
            custom.PairingRequested(token);
            const bool ok = status == Foundation::AsyncStatus::Completed &&
                            operation.GetResults().Status() == Enum::DevicePairingResultStatus::Paired;
            if (auto s = weak.lock()) {
                std::lock_guard guard(s->lock);
                s->busy = false;
                s->status = ok ? L"Emparejado" : L"No se pudo emparejar; prueba desde Configuración";
                s->notify();
            }
        });
}

void refresh(Panel &p) {
    bool busy, confirm, dirty;
    {
        std::lock_guard guard(p.state->lock);
        dirty = p.state->battery_dirty;
        p.state->battery_dirty = false;
    }
    if (dirty)
        p.levels = battery_levels();
    {
        std::lock_guard guard(p.state->lock);
        p.rows.clear();
        p.candidates.clear();
        for (const auto &[id, d] : p.state->mine) {
            const auto values = d.Properties();
            Row row{d.Name().c_str(),
                    ::winrt::unbox_value_or<bool>(values.TryLookup(L"System.Devices.Aep.IsConnected"), false), -1};
            const auto container =
                ::winrt::unbox_value_or<::winrt::guid>(values.TryLookup(L"System.Devices.Aep.ContainerId"), {});
            for (const auto &level : p.levels)
                if (level.first == container)
                    row.battery = level.second;
            p.rows.push_back(row);
        }
        for (const auto &[id, d] : p.state->found)
            if (!d.Name().empty() && d.Pairing().CanPair() && p.candidates.size() < shown)
                p.candidates.push_back(d);
        p.status = p.state->status;
        busy = p.state->busy;
        confirm = static_cast<bool>(p.state->deferral);
    }
    std::stable_partition(p.rows.begin(), p.rows.end(), [](const Row &r) { return r.connected; });
    ShowWindow(p.scan, confirm ? SW_HIDE : SW_SHOW);
    ShowWindow(p.yes, confirm ? SW_SHOW : SW_HIDE);
    ShowWindow(p.no, confirm ? SW_SHOW : SW_HIDE);
    gdi_engine::set_native_enabled(p.scan, !busy);
    for (int i = 0; i < shown; ++i) {
        ShowWindow(p.pair[i], i < static_cast<int>(p.candidates.size()) ? SW_SHOW : SW_HIDE);
        gdi_engine::set_native_enabled(p.pair[i], !busy);
    }
    InvalidateRect(p.window, nullptr, FALSE);
}

bool init(HWND h, RECT r, unsigned dpi, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        p.window = h;
        p.dpi = dpi;
        p.area = r;
        p.state->window = h;
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        auto button = [&](int id, const wchar_t *text, int right, int top, int width) {
            gdi_engine::ActionPresentation look;
            look.show_icon = false;
            const HWND b = gdi_engine::create_action_button(h, id, text, look);
            if (b) {
                gdi_engine::place(b, r.right - px(right + width), r.top + px(top), px(width), px(26));
                SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(p.font), TRUE);
            }
            return b;
        };
        p.scan = button(scan_id, L"Buscar dispositivos", 0, 154, 140);
        p.yes = button(yes_id, L"Sí", 76, 154, 70);
        p.no = button(no_id, L"No", 0, 154, 70);
        for (int i = 0; i < shown; ++i)
            p.pair[i] = button(pair_id + i, L"Emparejar", 0, 186 + i * 28, 100);
        p.paired = watch(p.state, true);
        refresh(p);
        return true;
    } catch (...) {
        return false;
    }
}

void destroy(HWND, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        answer(*p.state, false);
        {
            std::lock_guard guard(p.state->lock);
            p.state->window = nullptr;
        }
        stop(p.paired);
        stop(p.nearby);
    } catch (...) {}
}

void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        auto px = [dpi](int n) { return gdi_engine::scale(n, dpi); };
        gdi_engine::DrawContext c(dc, dpi, t);
        auto text = [&](int left, int top, int right, const std::wstring &value, COLORREF color,
                        UINT align = DT_LEFT) {
            c.text({left, r.top + px(top), right, r.top + px(top + 26)}, value.c_str(), p.font, color,
                   align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        };
        text(r.left, 0, r.right, L"Batería Bluetooth", t.text, DT_CENTER);
        std::wstring mine = L"Mis dispositivos";
        if (p.rows.size() > shown)
            mine += L" (+" + std::to_wstring(p.rows.size() - shown) + L" sin mostrar)";
        text(r.left, 26, r.right, mine, t.muted);
        for (int i = 0; i < shown && i < static_cast<int>(p.rows.size()); ++i) {
            const Row &row = p.rows[i];
            const int top = 48 + i * 26;
            text(r.left + px(8), top, r.right - px(200), row.name, t.text);
            const bool known = row.connected && row.battery >= 0;
            if (known) {
                RECT bar{r.right - px(190), r.top + px(top + 10), r.right - px(90), r.top + px(top + 16)};
                gdi_engine::fill(dc, bar, t.border);
                bar.right = bar.left + px(row.battery);
                gdi_engine::fill(dc, bar, row.battery <= 20 ? RGB(240, 160, 48) : RGB(60, 179, 113));
            }
            text(r.right - px(86), top, r.right,
                 known           ? std::to_wstring(row.battery) + L" %"
                 : row.connected ? L"Sin dato"
                                 : L"Desconectado",
                 t.muted, DT_RIGHT);
        }
        text(r.left, 154, r.right - px(156), p.status, t.muted);
        for (int i = 0; i < static_cast<int>(p.candidates.size()); ++i)
            text(r.left + px(8), 186 + i * 28, r.right - px(108), p.candidates[i].Name().c_str(), t.text);
    } catch (...) {}
}

bool message(HWND, UINT m, WPARAM w, LPARAM, LRESULT &out, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        if (m == changed) {
            refresh(p);
        } else if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
            const int id = LOWORD(w);
            if (id == scan_id) {
                stop(p.nearby);
                {
                    std::lock_guard guard(p.state->lock);
                    p.state->found.clear();
                    p.state->status = L"Buscando… pon el dispositivo en modo de emparejamiento";
                }
                p.nearby = watch(p.state, false);
                refresh(p);
            } else if (id == yes_id || id == no_id)
                answer(*p.state, id == yes_id);
            else if (id >= pair_id && id - pair_id < static_cast<int>(p.candidates.size()))
                start_pairing(p.state, p.candidates[id - pair_id]);
            else
                return false;
        } else
            return false;
        out = 0;
        return true;
    } catch (...) {
        return false;
    }
}
} // namespace

void show(HWND anchor, HFONT font) {
    Panel p;
    p.font = font;
    gdi_engine::PopupPanelConfig config;
    config.title = L"Batería Bluetooth";
    config.width = 480;
    config.height = 350;
    config.prefer_above = true;
    config.context = &p;
    config.initialize = init;
    config.destroy = destroy;
    config.paint = paint;
    config.message = message;
    gdi_engine::show_popup_panel(anchor, config);
}
} // namespace bluetooth_popup
