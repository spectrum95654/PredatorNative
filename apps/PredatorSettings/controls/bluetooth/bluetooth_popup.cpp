#include "bluetooth_popup.hpp"
#include "ui/dark_ui.hpp"
#include "controls/connectivity/radio/radio.hpp"
#include <GDIControls.hpp>
#include <GDIPopup.hpp>
#include <GDIVisualMetrics.hpp>
#include <setupapi.h>
#include <bluetoothapis.h>
#include <cwctype>
#include <devpropdef.h>
#include <unknwn.h>
#include <objbase.h>
#include <GDIDropdownModel.hpp>
#include <mmdeviceapi.h>
#include <devicetopology.h>
#include <detail/GDIPopupFrame.hpp>
#include "../popup_fit.hpp"
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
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
namespace Bt = ::winrt::Windows::Devices::Bluetooth;
namespace Foundation = ::winrt::Windows::Foundation;
using Devices = std::map<::winrt::hstring, Enum::DeviceInformation>;
constexpr UINT changed = WM_APP + 196;
constexpr int scan_id = 1, yes_id = 2, no_id = 3, pair_id = 100, connect_id = 200, unpair_id = 300, power_id = 50, pin_id = 51, status_timer = 0x5142, shown = 30, offered = 16;

// Shared with the WinRT callbacks, which run on other threads.
struct State {
    std::mutex lock;
    HWND window{};
    Devices mine, found;
    std::wstring status = L"Disponibles";
    Enum::DevicePairingRequestedEventArgs request{nullptr};
    Foundation::Deferral deferral{nullptr};
    bool wants_pin = false; // The pending request needs a PIN typed by the user.
    Bt::BluetoothLEDevice le{nullptr}; // Keeps a requested LE connection alive.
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
    ::winrt::hstring id;
    ::winrt::guid container;
    std::wstring category;
};

struct Panel {
    HFONT font{};
    HWND anchor{}, window{}, scan{}, yes{}, no{}, pair[offered]{}, connect[shown]{}, unpair[shown]{}, power{}, pin{};
    bool off = false;
    ::Radios::Session radios; // Same radio switch that Controles uses.
    unsigned dpi = 96;
    gdi_engine::ScrollBar bar;
    RECT area{};
    int status_top = 82;
    int labelled[shown]{}; // 1 connect, 2 disconnect, 3 confirm unpairing.
    ::winrt::hstring asking; // Device waiting for the unpair confirmation.
    ::winrt::hstring waiting; // Device whose connection change was requested.
    bool wanted = false;      // Connection state expected for it.
    std::wstring seen;        // Last status that armed the timer.
    std::shared_ptr<State> state = std::make_shared<State>();
    Enum::DeviceWatcher paired{nullptr}, nearby{nullptr};
    std::vector<Row> rows;
    std::vector<Enum::DeviceInformation> candidates;
    std::vector<std::pair<::winrt::guid, int>> levels;
    std::wstring status;
};

std::wstring category(const Enum::DeviceInformation &d) {
    const auto value = d.Properties().TryLookup(L"System.Devices.Aep.Category");
    if (value)
        if (const auto v = value.try_as<Foundation::IPropertyValue>();
            v && v.Type() == Foundation::PropertyType::StringArray) {
            ::winrt::com_array<::winrt::hstring> names;
            v.GetStringArray(names);
            std::wstring joined;
            for (const auto &name : names)
                joined += std::wstring(name.c_str()) + L";";
            return joined;
        }
    return {};
}

void icon(HDC dc, int x, int y, unsigned dpi, const std::wstring &kind, const gdi_engine::Theme &t) {
    const int size = gdi_engine::scale(18, dpi);
    auto has = [&](const wchar_t *word) { return kind.find(word) != std::wstring::npos; };
    if (has(L"Keyboard")) {
        gdi_engine::draw_predator(dc, x, y, size, gdi_engine::PredatorGlyph::RgbDeviceKeyboard, t.text, t.surface);
        return;
    }
    const auto glyph = has(L"Mouse")     ? gdi_engine::Glyph::Mouse
                       : has(L"Gam")     ? gdi_engine::Glyph::Gamepad
                       : has(L"Head")    ? gdi_engine::Glyph::Headphones
                       : has(L"Audio")   ? gdi_engine::Glyph::Volume
                       : has(L"Phone")   ? gdi_engine::Glyph::Smartphone
                       : has(L"Computer") ? gdi_engine::Glyph::System
                       : has(L"Print")   ? gdi_engine::Glyph::Printer
                                         : gdi_engine::Glyph::Bluetooth;
    gdi_engine::draw(dc, x, y, size, glyph, t.text, t.surface);
}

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
        {L"System.Devices.Aep.ContainerId", L"System.Devices.Aep.IsConnected", L"System.Devices.Aep.Category"});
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

void answer(State &s, bool accept, const std::wstring &pin = {}) {
    std::lock_guard guard(s.lock);
    if (!s.deferral || (accept && s.wants_pin && pin.empty()))
        return;
    if (accept) {
        if (s.wants_pin)
            s.request.Accept(::winrt::hstring(pin));
        else
            s.request.Accept();
    }
    s.wants_pin = false;
    s.deferral.Complete();
    s.deferral = nullptr;
    s.request = nullptr;
    s.status = accept ? L"Emparejando…" : L"Emparejamiento cancelado";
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
            const auto kind = args.PairingKind();
            const std::wstring pin = kind == Enum::DevicePairingKinds::ConfirmPinMatch ||
                                             kind == Enum::DevicePairingKinds::DisplayPin
                                         ? std::wstring(args.Pin().c_str())
                                         : L"";
            if (kind == Enum::DevicePairingKinds::ProvidePin) {
                if (!s->window)
                    return;
                s->request = args;
                s->deferral = args.GetDeferral();
                s->wants_pin = true;
                s->status = L"Escribe la clave del dispositivo";
            } else if (kind == Enum::DevicePairingKinds::ConfirmPinMatch) {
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
                   Enum::DevicePairingKinds::ConfirmPinMatch | Enum::DevicePairingKinds::ProvidePin)
        .Completed([weak, custom, token](auto const &operation, Foundation::AsyncStatus status) {
            custom.PairingRequested(token);
            const bool ok = status == Foundation::AsyncStatus::Completed &&
                            operation.GetResults().Status() == Enum::DevicePairingResultStatus::Paired;
            if (auto s = weak.lock()) {
                std::lock_guard guard(s->lock);
                s->busy = false;
                // The device may give up while the panel still waits for an answer.
                s->deferral = nullptr;
                s->request = nullptr;
                s->wants_pin = false;
                s->status = ok ? L"Emparejado" : L"No se pudo emparejar; prueba desde Configuración";
                s->notify();
            }
        });
}

void set_status(const std::weak_ptr<State> &weak, const wchar_t *value) {
    if (auto s = weak.lock()) {
        std::lock_guard guard(s->lock);
        s->busy = false;
        s->status = value;
        s->notify();
    }
}

// Classic audio devices accept a one-shot reconnect request on their driver filter.
bool reconnect_audio(const ::winrt::guid &container) {
    struct KsId {
        GUID set;
        ULONG id, flags;
    };
    struct KsControl : IUnknown {
        virtual HRESULT STDMETHODCALLTYPE KsProperty(KsId *, ULONG, void *, ULONG, ULONG *) = 0;
    };
    static const GUID control_iid{0x28F54685, 0x06FD, 0x11D2, {0xB2, 0x7A, 0x00, 0xA0, 0xC9, 0x22, 0x31, 0x96}};
    static const PROPERTYKEY key{{0x8C7ED206, 0x3F8A, 0x4827, {0xB3, 0xAB, 0xAE, 0x9E, 0x1F, 0xAE, 0xFC, 0x6C}}, 2};
    ::winrt::com_ptr<IMMDeviceEnumerator> list;
    ::winrt::com_ptr<IMMDeviceCollection> devices;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                list.put_void())) ||
        FAILED(list->EnumAudioEndpoints(eAll, DEVICE_STATEMASK_ALL, devices.put())))
        return false;
    UINT count = 0;
    devices->GetCount(&count);
    bool sent = false;
    for (UINT i = 0; i < count; ++i) {
        ::winrt::com_ptr<IMMDevice> endpoint, filter;
        ::winrt::com_ptr<IPropertyStore> store;
        if (FAILED(devices->Item(i, endpoint.put())) || FAILED(endpoint->OpenPropertyStore(STGM_READ, store.put())))
            continue;
        PROPVARIANT value{};
        const bool match = SUCCEEDED(store->GetValue(key, &value)) && value.vt == VT_CLSID &&
                           IsEqualGUID(*value.puuid, reinterpret_cast<const GUID &>(container));
        PropVariantClear(&value);
        ::winrt::com_ptr<IDeviceTopology> topology;
        ::winrt::com_ptr<IConnector> connector;
        LPWSTR id = nullptr;
        if (!match ||
            FAILED(endpoint->Activate(__uuidof(IDeviceTopology), CLSCTX_ALL, nullptr, topology.put_void())) ||
            FAILED(topology->GetConnector(0, connector.put())) || FAILED(connector->GetDeviceIdConnectedTo(&id)))
            continue;
        ::winrt::com_ptr<KsControl> control;
        if (SUCCEEDED(list->GetDevice(id, filter.put())) &&
            SUCCEEDED(filter->Activate(control_iid, CLSCTX_ALL, nullptr, control.put_void()))) {
            KsId request{{0x7FA06C40, 0xB8F6, 0x4C7E, {0x85, 0x56, 0xE8, 0xC3, 0x3A, 0x12, 0xE5, 0x4D}}, 0, 1};
            ULONG returned = 0;
            sent |= SUCCEEDED(control->KsProperty(&request, sizeof(request), nullptr, 0, &returned));
        }
        CoTaskMemFree(id);
    }
    return sent;
}

void connect_device(const std::shared_ptr<State> &state, const Row &row) {
    const std::weak_ptr<State> weak = state;
    if (std::wstring(row.id.c_str()).rfind(L"BluetoothLE#", 0) != 0) {
        set_status(weak, reconnect_audio(row.container) ? L"Conectando…"
                                                        : L"Enciéndelo o pulsa una tecla para conectarlo");
        return;
    }
    {
        std::lock_guard guard(state->lock);
        state->busy = true;
        state->status = L"Conectando…";
        state->notify();
    }
    Bt::BluetoothLEDevice::FromIdAsync(row.id).Completed([weak](auto const &op, Foundation::AsyncStatus status) {
        const auto s = weak.lock();
        const auto device = status == Foundation::AsyncStatus::Completed ? op.GetResults() : nullptr;
        if (!s || !device) {
            set_status(weak, L"No se pudo conectar");
            return;
        }
        {
            std::lock_guard guard(s->lock);
            s->le = device;
        }
        device.GetGattServicesAsync(Bt::BluetoothCacheMode::Uncached)
            .Completed([weak](auto const &services, Foundation::AsyncStatus done) {
                const bool ok = done == Foundation::AsyncStatus::Completed &&
                                services.GetResults().Status() ==
                                    Bt::GenericAttributeProfile::GattCommunicationStatus::Success;
                set_status(weak, ok ? L"Conectado" : L"No responde; comprueba que esté encendido");
            });
    });
}

// Drops the radio link; the pairing is kept.
bool disconnect_device(State &state, const ::winrt::hstring &id) {
    const std::wstring text = id.c_str();
    ULONGLONG address = 0;
    for (const wchar_t ch : text.substr(text.rfind(L'-') + 1)) {
        if (ch == L':')
            continue;
        if (!iswxdigit(ch))
            return false;
        address = address * 16 + (ch <= L'9' ? ch - L'0' : (ch | 32) - L'a' + 10);
    }
    {
        std::lock_guard guard(state.lock);
        state.le = nullptr;
    }
    BLUETOOTH_FIND_RADIO_PARAMS params{sizeof(params)};
    HANDLE radio = nullptr;
    const auto find = BluetoothFindFirstRadio(&params, &radio);
    if (!find)
        return false;
    DWORD n = 0;
    const DWORD disconnect = 0x41000C; // IOCTL_BTH_DISCONNECT_DEVICE
    const bool ok = DeviceIoControl(radio, disconnect, &address, sizeof(address), nullptr, 0, &n, nullptr) != 0;
    CloseHandle(radio);
    BluetoothFindRadioClose(find);
    return ok;
}

void resize(Panel &p, int wide, int content) {
    fit_scroll(p.window, p.anchor, p.dpi, p.area, wide, content, 26, p.bar);
}

void icon_button(HWND b, const wchar_t *name, gdi_engine::Glyph glyph, bool on = false, COLORREF ink = CLR_INVALID) {
    gdi_engine::ActionPresentation look;
    look.selected = on;
    look.icon_color = ink;
    look.custom_glyph = glyph;
    look.show_text = false;
    look.layout.icon_size = 16;
    look.layout.padding = 4;
    SetWindowTextW(b, name); // Accessible name.
    gdi_engine::set_action_presentation(b, look);
    gdi_engine::set_gdi_engine_tooltip(b, name);
}

void unpair_device(const std::shared_ptr<State> &state, const ::winrt::hstring &id) {
    Enum::DeviceInformation device{nullptr};
    {
        std::lock_guard guard(state->lock);
        const auto it = state->mine.find(id);
        if (it == state->mine.end())
            return;
        device = it->second;
        state->le = nullptr;
        state->busy = true;
        state->status = L"Desemparejando…";
        state->notify();
    }
    const std::weak_ptr<State> weak = state;
    device.Pairing().UnpairAsync().Completed([weak](auto const &op, Foundation::AsyncStatus status) {
        const bool ok = status == Foundation::AsyncStatus::Completed &&
                        op.GetResults().Status() == Enum::DeviceUnpairingResultStatus::Unpaired;
        set_status(weak, ok ? L"Desemparejado" : L"No se pudo desemparejar");
    });
}

void refresh(Panel &p) {
    bool busy, confirm, dirty, typing = false;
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
                    ::winrt::unbox_value_or<bool>(values.TryLookup(L"System.Devices.Aep.IsConnected"), false),
                    -1,
                    id,
                    ::winrt::unbox_value_or<::winrt::guid>(values.TryLookup(L"System.Devices.Aep.ContainerId"), {}),
                    category(d)};
            for (const auto &level : p.levels)
                if (level.first == row.container)
                    row.battery = level.second;
            p.rows.push_back(row);
        }
        for (const auto &[id, d] : p.state->found)
            if (!d.Name().empty() && d.Pairing().CanPair() && p.candidates.size() < offered)
                p.candidates.push_back(d);
        p.status = p.state->status;
        busy = p.state->busy;
        confirm = static_cast<bool>(p.state->deferral);
        typing = confirm && p.state->wants_pin;
    }
    const int radio = p.radios.Read(true);
    // Busy is also set while radios are first enumerated (radio < 0).
    const bool switching = radio >= 0 && p.radios.Busy();
    p.off = radio == 0;
    if (p.off) {
        busy = switching;
        p.status = busy                       ? L"Activando…"
                   : FAILED(p.radios.Error()) ? L"No se pudo activar Bluetooth"
                                              : L"Disponibles";
    }
    if (p.off) {
        stop(p.nearby);
        p.rows.clear();
        p.candidates.clear();
        p.waiting = p.asking = {};
        confirm = typing = false;
        answer(*p.state, false);
        std::lock_guard guard(p.state->lock);
        p.state->status = L"Disponibles";
        p.state->busy = false;
    } else if (switching) {
        p.status = L"Desactivando…";
        busy = true;
    } else if (FAILED(p.radios.Error()) && p.status == L"Disponibles") {
        p.status = L"No se pudo desactivar Bluetooth";
    }
    std::stable_partition(p.rows.begin(), p.rows.end(), [](const Row &r) { return r.connected; });
    if (p.rows.size() > shown)
        p.rows.erase(p.rows.begin() + shown, p.rows.end());

    for (const auto &row : p.rows)
        if (!p.waiting.empty() && row.id == p.waiting && row.connected == p.wanted) {
            p.waiting = {};
            p.status = p.wanted ? L"Conectado" : L"Desconectado";
            std::lock_guard guard(p.state->lock);
            p.state->status = p.status;
            p.state->busy = busy = false;
        }
    // Messages expire; a request without an answer gets twelve seconds.
    if (p.status != p.seen) {
        p.seen = p.status;
        const bool lasting = busy || confirm || p.status == L"Disponibles" || p.status == L"Buscando…";
        if (!p.waiting.empty())
            SetTimer(p.window, status_timer, 12000, nullptr);
        else if (lasting)
            KillTimer(p.window, status_timer);
        else
            SetTimer(p.window, status_timer, 4000, nullptr);
    }
    if (typing)
        p.candidates.clear(); // The PIN row takes their place.
    const int count = static_cast<int>(p.rows.size()), extra = static_cast<int>(p.candidates.size());
    p.status_top = p.off ? 58 : 52 + (count ? count : 1) * 30 + 4;
    int wide = 340;
    {
        const HDC dc = GetDC(p.window);
        const HGDIOBJ previous = SelectObject(dc, p.font);
        auto fit = [&](const std::wstring &value, int rest) {
            SIZE size{};
            GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(value.size()), &size);
            const int need = MulDiv(size.cx, 96, static_cast<int>(p.dpi)) + rest;
            if (need > wide)
                wide = need;
        };
        for (const auto &row : p.rows)
            fit(row.name, 210);
        for (const auto &device : p.candidates)
            fit(std::wstring(device.Name().c_str()), 142);
        fit(p.status, 180);
        SelectObject(dc, previous);
        ReleaseDC(p.window, dc);
    }
    wide = wide > 560 ? 560 : wide;
    resize(p, wide, p.off ? 90 : p.status_top + 36 + extra * 30 + (typing ? 34 : 0));
    auto px = [&](int n) { return gdi_engine::scale(n, p.dpi); };
    if (confirm)
        p.bar.set_position(p.status_top - 200); // La respuesta debe quedar a la vista.
    auto put = [&](HWND b, bool visible, int right, int top, int width) {
        if (top > 0) {
            const bool in = scroll_row(p.bar, top, 28, 26);
            visible = visible && in;
        }
        gdi_engine::place(b, p.area.right - px(right + width), p.area.top + px(top), px(width), px(28));
        ShowWindow(b, visible ? SW_SHOW : SW_HIDE);
    };
    // Header switch: shows the target state while Windows changes the radio.
    put(p.power, true, 0, 0, gdi_engine::switch_width);
    gdi_engine::set_toggle(p.power, p.off == switching);
    gdi_engine::set_native_enabled(p.power, radio >= 0 && !switching);
    put(p.scan, !confirm && !p.off, wide - 32, 0, 32);
    const bool appearing = typing && !(GetWindowLongPtrW(p.pin, GWL_STYLE) & WS_VISIBLE);
    const int answer_top = p.status_top + (typing ? 34 : 0);
    SetWindowTextW(p.yes, typing ? L"Enviar" : L"Sí");
    SetWindowTextW(p.no, typing ? L"Cancelar" : L"No");
    put(p.pin, typing, 190, answer_top, 140);
    put(p.yes, confirm, 96, answer_top, 86);
    put(p.no, confirm, 0, answer_top, 92);
    if (appearing) {
        SetWindowTextW(p.pin, L"");
        SetFocus(p.pin);
    }
    gdi_engine::set_native_enabled(p.scan, !busy);
    for (int i = 0; i < shown; ++i) {
        const bool asked = i < count && p.rows[i].id == p.asking;
        const int label = asked ? 3 : i < count && p.rows[i].connected ? 2 : 1;
        if (p.labelled[i] != label) {
            p.labelled[i] = label;
            icon_button(p.connect[i], label == 3   ? L"Sí, desemparejar"
                                      : label == 2 ? L"Desconectar"
                                                   : L"Conectar",
                        label == 3 ? gdi_engine::Glyph::Success : gdi_engine::Glyph::Bluetooth, label == 2,
                        label == 3 ? RGB(240, 112, 112) : CLR_INVALID);
            icon_button(p.unpair[i], asked ? L"Cancelar" : L"Desemparejar",
                        asked ? gdi_engine::Glyph::Error : gdi_engine::Glyph::Delete);
        }
        put(p.connect[i], i < count, 40, 52 + i * 30, 34);
        put(p.unpair[i], i < count, 0, 52 + i * 30, 34);
        gdi_engine::set_native_enabled(p.connect[i], !busy);
        gdi_engine::set_native_enabled(p.unpair[i], !busy);
    }
    for (int i = 0; i < offered; ++i) {
        put(p.pair[i], i < extra, 0, p.status_top + 34 + i * 30, 104);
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
        auto button = [&](int id, const wchar_t *text, gdi_engine::Glyph glyph) {
            gdi_engine::ActionPresentation look;
            look.custom_glyph = glyph;
            look.layout.icon_size = 16;
            look.layout.padding = 4;
            const HWND b = gdi_engine::create_action_button(h, id, text, look);
            if (b)
                SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(p.font), TRUE);
            return b;
        };
        p.scan = button(scan_id, L"Buscar dispositivos", gdi_engine::Glyph::Search);
        p.yes = button(yes_id, L"Sí", gdi_engine::Glyph::Success);
        p.no = button(no_id, L"No", gdi_engine::Glyph::Error);
        for (int i = 0; i < shown; ++i)
            p.connect[i] = button(connect_id + i, L"Conectar", gdi_engine::Glyph::Bluetooth);
        for (int i = 0; i < shown; ++i)
            p.unpair[i] = button(unpair_id + i, L"Desemparejar", gdi_engine::Glyph::Delete);
        for (int i = 0; i < offered; ++i)
            p.pair[i] = button(pair_id + i, L"Emparejar", gdi_engine::Glyph::Add);
        icon_button(p.scan, L"Buscar dispositivos", gdi_engine::Glyph::Refresh);
        gdi_engine::set_gdi_engine_tooltip(p.scan, L"Buscar dispositivos: pon el dispositivo en modo de emparejamiento");
        // The label is the accessible name; the switch width leaves no room to draw it.
        p.power = gdi_engine::create_toggle(h, power_id, L"Bluetooth");
        gdi_engine::set_gdi_engine_tooltip(p.power, L"Activar o desactivar Bluetooth");
        p.pin = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_TABSTOP | WS_BORDER | ES_CENTER | ES_AUTOHSCROLL,
                                0, 0, 0, 0, h, reinterpret_cast<HMENU>(static_cast<INT_PTR>(pin_id)),
                                GetModuleHandleW(nullptr), nullptr);
        SendMessageW(p.pin, WM_SETFONT, reinterpret_cast<WPARAM>(p.font), TRUE);
        SendMessageW(p.pin, EM_SETLIMITTEXT, 16, 0);
        p.radios.Open(h, changed, 0);
        p.paired = watch(p.state, true);
        refresh(p);
        return true;
    } catch (...) {
        return false;
    }
}

void destroy(HWND, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    static_cast<Panel *>(context)->bar.destroy();
    try {
        p.radios.Close();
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
        r.right = p.area.right;
        gdi_engine::DrawContext c(dc, dpi, t);
        auto text = [&](int left, int top, int right, const std::wstring &value, COLORREF color,
                        UINT align = DT_LEFT) {
            c.text({left, r.top + px(top), right, r.top + px(top + 28)}, value.c_str(), p.font, color,
                   align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        };
        SIZE title{};
        const HGDIOBJ previous = SelectObject(dc, p.font);
        GetTextExtentPoint32W(dc, L"Bluetooth", 9, &title);
        SelectObject(dc, previous);
        const int start = (r.left + r.right - title.cx - px(22)) / 2;
        gdi_engine::draw(dc, start + px(8), r.top + px(14), px(16),
                         p.off ? gdi_engine::Glyph::BluetoothOff : gdi_engine::Glyph::Bluetooth, t.text, t.surface);
        text(start + px(22), 0, r.right, L"Bluetooth", t.text);
        if (p.off) {
            text(r.left, 30, r.right, L"Bluetooth está desactivado", t.muted, DT_CENTER);
            if (p.status != L"Disponibles")
                text(r.left, p.status_top, r.right, p.status, t.muted, DT_CENTER);
            return;
        }
        const int saved = SaveDC(dc);
        if (p.bar.visible())
            IntersectClipRect(dc, r.left, r.top + px(26), r.right, r.top + px(popup_limit));
        r.top -= px(p.bar.position());
        text(r.left, 26, r.right, L"Mis dispositivos", t.muted);
        if (p.rows.empty())
            text(r.left, 52, r.right, L"No hay dispositivos emparejados", t.muted);
        for (int i = 0; i < static_cast<int>(p.rows.size()); ++i) {
            const Row &row = p.rows[i];
            const int top = 52 + i * 30;
            icon(dc, r.left + px(10), r.top + px(top + 14), dpi, row.category, t);
            text(r.left + px(28), top, r.right - px(172), p.asking == row.id ? L"¿Desemparejar " + row.name + L"?" : row.name, t.text);
            if (!row.connected || p.asking == row.id)
                continue;
            if (row.battery >= 0) {
                // Battery shaped icon: outline, terminal and level.
                const int x = r.right - px(166), y = r.top + px(top + 8);
                gdi_engine::fill(dc, {x, y, x + px(26), y + px(13)}, t.muted);
                gdi_engine::fill(dc, {x + px(1), y + px(1), x + px(25), y + px(12)}, t.surface);
                gdi_engine::fill(dc, {x + px(26), y + px(4), x + px(28), y + px(9)}, t.muted);
                gdi_engine::fill(dc, {x + px(3), y + px(3), x + px(3) + px(row.battery * 20 / 100), y + px(10)},
                                 row.battery <= 20 ? RGB(240, 160, 48) : RGB(60, 179, 113));
            }
            text(r.right - px(132), top, r.right - px(80),
                 row.battery >= 0 ? std::to_wstring(row.battery) + L" %" : L"Sin dato", t.muted, DT_RIGHT);
        }
        text(r.left, p.status_top, r.right, p.status, t.muted);
        for (int i = 0; i < static_cast<int>(p.candidates.size()); ++i) {
            const int top = p.status_top + 34 + i * 30;
            icon(dc, r.left + px(10), r.top + px(top + 14), dpi, category(p.candidates[i]), t);
            text(r.left + px(28), top, r.right - px(110), p.candidates[i].Name().c_str(), t.text);
        }
        RestoreDC(dc, saved);
    } catch (...) {}
}

bool message(HWND, UINT m, WPARAM w, LPARAM l, LRESULT &out, void *context) noexcept {
    auto &p = *static_cast<Panel *>(context);
    try {
        if (m == changed || popup_scrolled(m, w, l, p.bar)) {
            refresh(p);
        } else if (m == WM_TIMER && w == status_timer) {
            KillTimer(p.window, status_timer);
            p.waiting = {};
            {
                std::lock_guard guard(p.state->lock);
                auto &status = p.state->status;
                if (!status.empty() && status.back() == L'…')
                    status = p.wanted ? L"No se pudo conectar" : L"No se pudo desconectar";
                else
                    status = L"Disponibles";
                p.state->busy = false;
            }
            refresh(p);
        } else if (m == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
            const int id = LOWORD(w);
            if (id == power_id) {
                p.radios.Toggle(true); // true selects the Bluetooth radio.
                refresh(p);
            }
            // Enter in the PIN box arrives as IDOK, which has the same value as scan_id.
            else if (id == scan_id && GetFocus() != p.pin) {
                stop(p.nearby);
                {
                    std::lock_guard guard(p.state->lock);
                    p.state->found.clear();
                    p.state->status = L"Buscando…";
                }
                p.nearby = watch(p.state, false);
                refresh(p);
            } else if (id >= unpair_id && id - unpair_id < static_cast<int>(p.rows.size())) {
                const auto &device = p.rows[id - unpair_id].id;
                p.asking = p.asking == device ? ::winrt::hstring{} : device;
                refresh(p);
            } else if (id >= connect_id && id - connect_id < static_cast<int>(p.rows.size()))
            {
                const Row row = p.rows[id - connect_id];
                if (row.id == p.asking) {
                    p.asking = {};
                    unpair_device(p.state, row.id);
                    refresh(p);
                } else if (!row.connected) {
                    p.waiting = row.id;
                    p.wanted = true;
                    p.seen.clear();
                    connect_device(p.state, row);
                }
                else {
                    const bool ok = disconnect_device(*p.state, row.id);
                    p.waiting = ok ? row.id : ::winrt::hstring{};
                    p.wanted = false;
                    p.seen.clear();
                    {
                        std::lock_guard guard(p.state->lock);
                        p.state->status = ok ? L"Desconectando…" : L"Windows no permitió desconectarlo";
                    }
                    refresh(p);
                }
            }
            else if (id == yes_id || id == no_id || (id == scan_id && GetFocus() == p.pin)) {
                wchar_t pin[17]{};
                GetWindowTextW(p.pin, pin, 17);
                answer(*p.state, id != no_id, pin);
            }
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
    p.anchor = anchor;
    p.font = font;
    gdi_engine::PopupPanelConfig config;
    config.title = L"Bluetooth";
    config.width = 480;
    config.height = 200;
    config.prefer_above = false;
    config.context = &p;
    config.initialize = init;
    config.destroy = destroy;
    config.paint = paint;
    config.message = message;
    gdi_engine::show_popup_panel(anchor, config);
}
} // namespace bluetooth_popup

namespace bluetooth_popup {
std::wstring summary() {
    BLUETOOTH_DEVICE_SEARCH_PARAMS params{sizeof(params)};
    params.fReturnAuthenticated = params.fReturnRemembered = params.fReturnConnected = TRUE;
    BLUETOOTH_DEVICE_INFO info{sizeof(info)};
    const auto find = BluetoothFindFirstDevice(&params, &info);
    if (!find)
        return {};
    std::vector<BLUETOOTH_DEVICE_INFO> connected;
    do {
        if (info.fConnected)
            connected.push_back(info);
    } while (BluetoothFindNextDevice(find, &info));
    BluetoothFindDeviceClose(find);
    if (connected.empty())
        return {};
    // The hands-free battery node carries the device address in its instance id.
    static const DEVPROPKEY battery{{0x104EA319, 0x6EE2, 0x4701, {0xBD, 0x47, 0x8D, 0xDB, 0xF4, 0x25, 0xBB, 0xE5}}, 2};
    std::vector<std::pair<std::wstring, int>> levels;
    const HDEVINFO list = SetupDiGetClassDevsW(nullptr, L"BTHENUM", nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (list != INVALID_HANDLE_VALUE) {
        SP_DEVINFO_DATA dev{sizeof(dev)};
        for (DWORD i = 0; SetupDiEnumDeviceInfo(list, i, &dev); ++i) {
            DEVPROPTYPE type{};
            BYTE level = 0;
            wchar_t id[512]{};
            if (SetupDiGetDevicePropertyW(list, &dev, &battery, &type, &level, sizeof(level), nullptr, 0) &&
                level <= 100 && SetupDiGetDeviceInstanceIdW(list, &dev, id, 512, nullptr))
                levels.emplace_back(id, level);
        }
        SetupDiDestroyDeviceInfoList(list);
    }
    std::wstring result;
    for (const auto &d : connected) {
        wchar_t address[16]{};
        swprintf_s(address, 16, L"%012llX", d.Address.ullLong);
        result += (result.empty() ? L"" : L", ") + std::wstring(d.szName);
        for (const auto &[id, level] : levels)
            if (id.find(address) != std::wstring::npos) {
                result += L" " + std::to_wstring(level) + L" %";
                break;
            }
    }
    return result;
}
} // namespace bluetooth_popup
