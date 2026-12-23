#pragma once
#include "dark_ui.hpp"
#include "preferences_store.hpp"
#include "settings_panel.hpp"
#include "settings_model.hpp"
#include "ui_status.hpp"
#include "controls/Audio.h"
#include "controls/WindowsToggles.hpp"
#include "devices_panel.hpp"
#include "advanced_audio.hpp"
#include "controls/Radio.h"
#include "controls/Performance.h"
#include "controls/SystemActions.h"
#include "controls/gpu_telemetry.hpp"
#include "controls/gpu_model.hpp"
#include "brightness_model.hpp"
#include <cstring>
#include <cwchar>
#include <GDIPopup.hpp>
#include <GDIList.hpp>
#include <memory>
#include "predator/profiles.hpp"
#include "predator/sensors.hpp"
#include "predator/battery.hpp"
#include "../common/ipc_names.hpp"
#include "predator/wmi.hpp"
#include <shellapi.h>
#include <thread>
#include <atomic>
#include <vector>
#include <set>
#include <powrprof.h>
#include <reason.h>
#include <GDILoading.hpp>

namespace controls_panel {
inline constexpr UINT audio_message = WM_APP + 110, radio_message = WM_APP + 111,
                      sample_message = WM_APP + 112, display_done = WM_APP + 114,
                      brightness_done = WM_APP + 115, initialize_message = WM_APP + 116,
                      brightness_event_message = WM_APP + 118, night_event_message = WM_APP + 119,
                      energy_event_message = WM_APP + 120;
inline constexpr UINT_PTR energy_verify_timer = 2;
inline constexpr GUID brightness_event_guid = {
    0x8ffee2c6, 0x2d01, 0x46be, {0xad, 0xb9, 0x39, 0x8a, 0xdd, 0xc5, 0xb4, 0xff}};
inline constexpr int wifi_id = 1101, bt_id = 1102, touch_id = 1103, mic_id = 1104, brightness_id = 1105,
                     power_id = 1106, project_id = 1107, hz_id = 1108, volume_id = 1109, mute_id = 1110,
                     output_id = 1111, input_id = 1112, performance_id = 1113, drr_id = 1114,
                     devices_id = 1115, audio_advanced_id = 1116, taskbar_id = 1117, night_id = 1118,
                     energy_id = 1119;

// Event subscription is scoped to the visible Controls panel, like audio/radio.
// The sink never touches HWND controls from a WMI callback thread.
class BrightnessEventSink final : public IWbemObjectSink {
    std::atomic<ULONG> refs{1};
    std::atomic<HWND> receiver;
    WPARAM serial;
    std::wstring instance;

public:
    BrightnessEventSink(HWND h, WPARAM g, const std::wstring &name)
        : receiver(h), serial(g), instance(name) {}

    void detach() noexcept {
        receiver.store(nullptr);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IWbemObjectSink) {
            *out = static_cast<IWbemObjectSink *>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refs;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        auto n = --refs;
        if (!n)
            delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE Indicate(LONG n, IWbemClassObject **items) override {
        for (LONG i = 0; items && i < n; ++i)
            try {
                if (!items[i] || predator::wmi_text(items[i], L"InstanceName") != instance)
                    continue;
                auto value = predator::wmi_number(items[i], L"Brightness");
                if (value <= 100)
                    if (auto h = receiver.load())
                        PostMessageW(h, brightness_event_message, serial, static_cast<LPARAM>(value));
            } catch (...) {}
        return WBEM_S_NO_ERROR;
    }

    HRESULT STDMETHODCALLTYPE SetStatus(LONG, HRESULT, BSTR, IWbemClassObject *) override {
        return WBEM_S_NO_ERROR;
    }
};

struct BrightnessEvents {
    predator::Wmi w{L"ROOT\\WMI"};
    predator::ComPtr<BrightnessEventSink> sink;
    bool subscribed = false;

    BrightnessEvents(HWND h, WPARAM g, const std::wstring &name) {
        sink.Attach(new BrightnessEventSink(h, g, name));

        struct B {
            BSTR v;

            explicit B(const wchar_t *t) : v(SysAllocString(t)) {
                if (!v)
                    throw std::bad_alloc();
            }

            ~B() {
                SysFreeString(v);
            }
        } lang(L"WQL"), query(L"SELECT * FROM WmiMonitorBrightnessEvent");

        predator::hr_check(w.services()->ExecNotificationQueryAsync(lang.v, query.v, 0, nullptr, sink.Get()),
                           "Brightness event");
        subscribed = true;
    }

    ~BrightnessEvents() {
        if (sink)
            sink->detach();
        if (subscribed)
            w.services()->CancelAsyncCall(sink.Get());
    }
};

// Discover the active panel and its supported levels once, not on each slider write.
struct BrightnessTarget {
    std::wstring instance, path;
    std::vector<unsigned> levels;
    int current = -1;
};

inline BrightnessTarget discover_brightness() {
    BrightnessTarget target;
    predator::Wmi w(L"ROOT\\WMI");
    auto items =
        w.query(L"SELECT CurrentBrightness, InstanceName, Level FROM WmiMonitorBrightness WHERE Active=TRUE");
    if (items.size() != 1)
        return {};
    auto value = predator::wmi_number(items.front().Get(), L"CurrentBrightness");
    if (value > 100)
        return {};
    target.current = static_cast<int>(value);
    target.instance = predator::wmi_text(items.front().Get(), L"InstanceName");
    VARIANT levels{};
    VariantInit(&levels);
    if (SUCCEEDED(items.front()->Get(L"Level", 0, &levels, nullptr, nullptr)) &&
        levels.vt == (VT_ARRAY | VT_UI1) && levels.parray && SafeArrayGetDim(levels.parray) == 1) {
        LONG lo = 0, hi = -1;
        if (SUCCEEDED(SafeArrayGetLBound(levels.parray, 1, &lo)) &&
            SUCCEEDED(SafeArrayGetUBound(levels.parray, 1, &hi)) && hi >= lo && hi - lo < 256) {
            for (LONG i = lo; i <= hi; ++i) {
                BYTE n = 0;
                if (SUCCEEDED(SafeArrayGetElement(levels.parray, &i, &n)) && n <= 100)
                    target.levels.push_back(n);
            }
        }
    }
    VariantClear(&levels);
    auto methods = w.query(L"SELECT * FROM WmiMonitorBrightnessMethods WHERE Active=TRUE");
    for (auto &item : methods)
        if (predator::wmi_text(item.Get(), L"InstanceName") == target.instance) {
            target.path = predator::wmi_text(item.Get(), L"__PATH");
            if (!target.path.empty())
                return target;
        }
    return {};
}

inline int write_brightness(const BrightnessTarget &target, unsigned requested) {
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
    predator::Wmi w(L"ROOT\\WMI");
    predator::WmiObject cls, signature, in, out;
    auto svc = w.services();

    struct B {
        BSTR v;

        explicit B(const wchar_t *p) : v(SysAllocString(p)) {}

        ~B() {
            SysFreeString(v);
        }
    } cn(L"WmiMonitorBrightnessMethods"), method(L"WmiSetBrightness"), object(target.path.c_str());

    predator::hr_check(svc->GetObject(cn.v, 0, nullptr, cls.GetAddressOf(), nullptr), "Brightness class");
    predator::hr_check(cls->GetMethod(method.v, 0, signature.GetAddressOf(), nullptr), "Brightness method");
    predator::hr_check(signature->SpawnInstance(0, in.GetAddressOf()), "Brightness input");
    VARIANT arg{};
    arg.vt = VT_I4;
    arg.lVal = 0;
    predator::hr_check(in->Put(L"Timeout", 0, &arg, 0), "Brightness timeout");
    arg.vt = VT_UI1;
    arg.bVal = static_cast<BYTE>(value);
    predator::hr_check(in->Put(L"Brightness", 0, &arg, 0), "Brightness value");
    predator::hr_check(svc->ExecMethod(object.v, method.v, 0, nullptr, in.Get(), out.GetAddressOf(), nullptr),
                       "Brightness apply");
    if (!out) {
        OutputDebugStringW(L"WmiSetBrightness: missing output\n");
        return -1;
    }
    auto status = predator::wmi_number(out.Get(), L"ReturnValue");
    if (status != 0) {
        auto message = L"WmiSetBrightness ReturnValue: " + std::to_wstring(status) + L"\n";
        OutputDebugStringW(message.c_str());
        return -1;
    }
    return static_cast<int>(value);
}

inline std::wstring percent(int n) {
    return n < 0 ? L"—" : std::to_wstring(n) + L" %";
}

inline std::wstring temp(std::optional<uint16_t> n) {
    return n ? std::to_wstring(*n) + L" °C" : L"—";
}

struct Panel {
    HWND panel{}, parent{};
    HFONT font{}, values{};
    int dpi = 96;
    bool shown = false, expanded = false, updating = false, touch_pending = false, display_busy = false,
         reopening_frequency = false;
    WPARAM generation = 0;
    unsigned perf_serial = 0;
    std::atomic<bool> sample_active{false}, performance_active{false};
    std::thread worker;
    Audio::Session audio;
    Radios::Session radios;
    Performance::Meter meter;
    std::shared_ptr<gpu_telemetry::Meter> gpu_meter;
    HWND battery{}, battery_flow{}, battery_detail{}, battery_rate{}, battery_time{}, bar{}, wifi{}, bt{},
        touchpad{}, mic{}, taskbar{}, night{}, energy{}, bright{}, bright_value{}, power{}, projection{},
        frequency{}, frequency_loading{}, volume{}, volume_value{}, audio_format{}, mute{}, output{}, input{},
        performance{}, devices{}, audio_advanced{};
    std::array<HWND, 4> metric_values{}, metric_bars{};
    std::array<HWND, 3> temperatures{};
    std::vector<unsigned> rates;
    std::wstring display_name;
    std::optional<bool> touch_enabled;
    SystemActions::DynamicRefresh dynamic_refresh{};

    struct DisplayResult {
        std::vector<unsigned> rates;
        std::wstring name;
        SystemActions::DynamicRefresh drr{};
        unsigned current = 0;
        bool failed = false;
    };

    DisplayResult display_result;
    std::thread display_worker, brightness_worker;
    bool reopen_after_read = false, display_dirty = false, brightness_read_pending = false;
    int brightness_result = -1;
    bool brightness_write = false;
    HPOWERNOTIFY brightness_notify{};
    std::unique_ptr<BrightnessEvents> brightness_events;
    bool brightness_event_attempted = false;
    BrightnessTarget brightness_target, brightness_discovery;
    BrightnessModel brightness_model;
    bool brightness_ready = false;
    ULONGLONG next_brightness_write = 0;
    windows_toggles::RegistryWatch night_watch, energy_watch;
    HPOWERNOTIFY energy_notify{};
    windows_toggles::PublishEnergy energy_publish{};
    int energy_state = -1, energy_pending = -1;
    ULONGLONG energy_verify_due = 0;
    ULONGLONG battery_tick = 0;

    struct Sample {
        SYSTEM_POWER_STATUS sys{};
        bool valid = false;
        std::optional<predator::PowerSource> source;
        predator::BatteryTelemetry battery;
        predator::Sensors sensors;
        gpu_telemetry::Sample gpu;
        bool performance = false;
        unsigned perf_tag = 0;
    } sample;

    int px(int v) const {
        return MulDiv(v, dpi, 96);
    }

    static constexpr int gap = predator::settings::layout::vertical_gap;
    static constexpr int card_top = 100 + gap, slider_y = card_top + 10 + 32 + gap + 3,
                         combo_y = slider_y + 29 + gap, combo2_y = combo_y + 30 + gap,
                         card_bottom = combo2_y + 30 + gap, perf_top = card_bottom + gap, perf_y = perf_top,
                         metrics_y = perf_y + 30 + gap, metrics2_y = metrics_y + 42 + gap,
                         temps_y = metrics2_y + 52 + gap;

    int height() const {
        return expanded ? temps_y + 24 + 2 * gap : perf_y + 30 + 2 * gap;
    }

    HWND add(gdi_engine::NativeHostKind kind, const wchar_t *t, DWORD style, int x, int y, int width, int ht,
             int id = 0) {
        auto h = gdi_engine::create_native_control(
            0, kind, t, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y), px(width), px(ht),
            panel, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr,
            dark_ui::theme);
        if (!h)
            throw std::runtime_error("Controls window");
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return h;
    }

    HWND label(const wchar_t *t, int x, int y, int w, int h = 20, DWORD style = 0) {
        return add(gdi_engine::NativeHostKind::Label, t, style, x, y, w, h);
    }

    HWND combo(int id, int x, int y, int w) {
        return add(gdi_engine::NativeHostKind::Dropdown, L"", CBS_DROPDOWNLIST | WS_TABSTOP, x, y, w, 30, id);
    }

    HWND button(const wchar_t *t, int id, int x, int y, int w,
                gdi_engine::Glyph glyph = gdi_engine::Glyph::Count,
                gdi_engine::ActionIconPainter painter = nullptr, int h = 30, bool icon_only = false) {
        gdi_engine::ActionPresentation p;
        p.custom_glyph = glyph;
        p.painter = painter;
        p.show_icon = glyph != gdi_engine::Glyph::Count || painter;
        p.show_text = !icon_only;
        p.layout.icon_size = 18;
        p.layout.padding = 4;
        auto control = gdi_engine::create_action_button(panel, id, t, p);
        if (!control)
            throw std::runtime_error("Controls button");
        gdi_engine::place(control, px(x), px(y), px(w), px(h));
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return control;
    }

    void state_button(HWND h, gdi_engine::Glyph glyph, int state,
                      gdi_engine::ActionIconPainter painter = nullptr, bool icon_only = true) {
        gdi_engine::ActionPresentation p;
        p.custom_glyph = glyph;
        p.painter = painter;
        p.show_icon = true;
        p.show_text = !icon_only;
        p.layout.icon_size = 18;
        p.layout.padding = 4;
        p.selected = state == 1;
        if (!icon_only)
            p.layout.alignment = gdi_engine::ActionAlignment::Start;
        gdi_engine::set_action_presentation(h, p);
        gdi_engine::set_native_enabled(h, state >= 0);
    }

    HWND progress(int id, int x, int y, int w, int h, bool green = false) {
        gdi_engine::ProgressOptions options;
        options.label = gdi_engine::ProgressLabel::Hidden;
        if (green)
            options.status = gdi_engine::ProgressStatus::Success;
        auto control = gdi_engine::create_progress(panel, id, 0, 100, 0, options);
        if (!control)
            throw std::runtime_error("Controls progress");
        gdi_engine::place(control, px(x), px(y), px(w), px(h));
        return control;
    }

    static void set(HWND h, const std::wstring &s) {
        gdi_engine::set_native_text(h, s.c_str());
    }

    static void append(HWND h, const wchar_t *s) {
        SendMessageW(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
    }

    static int selected(HWND h) {
        return static_cast<int>(SendMessageW(h, CB_GETCURSEL, 0, 0));
    }

    static void select(HWND h, int n) {
        SendMessageW(h, CB_SETCURSEL, n, 0);
    }

    static void slider(HWND h, int n) {
        gdi_engine::sync_native_slider(h, n, n >= 0);
    }

    void create(HWND p, HFONT f, HFONT v, int d, int top) {
        parent = p;
        font = f;
        values = v;
        dpi = d;
        WNDCLASSW wc{};
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpfnWndProc = proc;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"PredatorNative.Controls";
        if (!RegisterClassW(&wc))
            throw std::runtime_error("Controls class");
        panel = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, L"",
                                WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, px(top), px(618),
                                px(height()), p, nullptr, wc.hInstance, this);
        if (!panel)
            throw std::runtime_error("Controls panel");
        // Approved design: one battery surface with eight icon-only buttons,
        // two compact display/audio columns, expandable two-by-two performance.
        battery = label(L"—", 83, 9, 121, 30);
        SendMessageW(battery, WM_SETFONT, reinterpret_cast<WPARAM>(values), TRUE);
        battery_flow = label(L"—", 83, 39, 121, 20);
        bar = progress(1120, 28, 60, 562, 6, true);
        battery_detail = label(L"—", 44, 72, 290, 20);
        battery_rate = label(L"—", 347, 72, 85, 20, SS_RIGHT);
        battery_time = label(L"—", 440, 72, 150, 20, SS_RIGHT);
        wifi = button(L"Wi-Fi", wifi_id, 210, 10, 42, gdi_engine::Glyph::Wifi, nullptr, 42, true);
        bt = button(L"Bluetooth", bt_id, 258, 10, 42, gdi_engine::Glyph::Bluetooth, nullptr, 42, true);
        touchpad = button(L"Touchpad", touch_id, 306, 10, 42, gdi_engine::Glyph::Count,
                          gdi_engine::predator_action_icon<dark_ui::PG::OsdTouchpadEnabled>, 42, true);
        mic = button(L"Micrófono", mic_id, 354, 10, 42, gdi_engine::Glyph::Count,
                     gdi_engine::predator_action_icon<dark_ui::PG::OsdMicActive>, 42, true);
        taskbar = button(L"Ocultar automáticamente la barra de tareas", taskbar_id, 402, 10, 42,
                         gdi_engine::Glyph::Taskbar, nullptr, 42, true);
        EnableWindow(taskbar, FALSE);
        night =
            button(L"Luz nocturna", night_id, 450, 10, 42, gdi_engine::Glyph::NightLight, nullptr, 42, true);
        EnableWindow(night, FALSE);
        energy =
            button(L"Ahorro de energía", energy_id, 498, 10, 42, gdi_engine::Glyph::Leaf, nullptr, 42, true);
        EnableWindow(energy, FALSE);
        power = button(L"Alimentación", power_id, 546, 10, 42, gdi_engine::Glyph::Power, nullptr, 42, true);
        label(L"Pantalla", 53, card_top + 8, 155);
        bright_value = label(L"—", 244, card_top + 8, 49, 20, SS_RIGHT);
        bright = add(gdi_engine::NativeHostKind::Slider, L"", TBS_NOTICKS | WS_TABSTOP, 57, slider_y, 220, 26,
                     brightness_id);
        label(L"Audio", 349, card_top + 8, 155);
        volume_value = label(L"—", 506, card_top + 8, 49, 20, SS_RIGHT);
        audio_advanced =
            button(L"Audio avanzado", audio_advanced_id, 558, card_top + 10, 32, gdi_engine::Glyph::Count,
                   gdi_engine::predator_action_icon<dark_ui::PG::ActionGear>, 32, true);
        audio_format = label(L"—", 326, card_top + 28, 228, 18, SS_CENTER);
        mute = button(L"Silenciar audio", mute_id, 326, slider_y - 3, 32, gdi_engine::Glyph::Volume, nullptr,
                      32, true);
        volume = add(gdi_engine::NativeHostKind::Slider, L"", TBS_NOTICKS | WS_TABSTOP, 370, slider_y, 220,
                     26, volume_id);
        // Ambos están sobre una tarjeta: sin rectángulo del color del fondo general.
        for (HWND s : {bright, volume})
            gdi_engine::set_slider_style(s, {true, true});
        projection = combo(project_id, 53, combo_y, 240);
        for (auto x : {L"Solo pantalla del PC", L"Duplicar", L"Extender", L"Solo segunda pantalla"})
            append(projection, x);
        output = combo(output_id, 349, combo_y, 241);
        frequency = combo(hz_id, 53, combo2_y, 240);
        append(frequency, L"Consultar frecuencias");
        select(frequency, 0);
        frequency_loading = button(L"Consultando…", drr_id, 53, combo2_y, 240);
        ShowWindow(frequency_loading, SW_HIDE);
        input = combo(input_id, 349, combo2_y, 241);
        performance = button(L"Rendimiento", performance_id, 16, perf_y, 290, gdi_engine::Glyph::Activity);
        devices = button(L"Dispositivos conectados", devices_id, 312, perf_y, 290, gdi_engine::Glyph::Usb);
        const int mx[] = {29, 315, 29, 315}, my[] = {metrics_y, metrics_y, metrics2_y, metrics2_y};
        for (int i = 0; i < 4; ++i) {
            metric_values[i] = label(L"—", mx[i] + 123, my[i], 150, 22, SS_RIGHT);
            metric_bars[i] = progress(1130 + i, mx[i], my[i] + 25, 273, 6);
            ShowWindow(metric_values[i], SW_HIDE);
            ShowWindow(metric_bars[i], SW_HIDE);
        }
        for (int i = 0; i < 3; ++i) {
            temperatures[i] = label(L"—", i == 0 ? 50 : i == 1 ? 241 : 430, temps_y, 155, 24);
            ShowWindow(temperatures[i], SW_HIDE);
        }
        layout();
    }

    void layout() {
        if (!panel)
            return;
        SetWindowPos(panel, nullptr, 0, 0, px(618), px(height()), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        set(performance, L"Rendimiento");
        state_button(performance, gdi_engine::Glyph::Activity, expanded ? 1 : 0, nullptr, false);
        for (auto h : metric_values)
            gdi_engine::set_native_visible(h, expanded);
        for (auto h : metric_bars)
            gdi_engine::set_native_visible(h, expanded);
        for (auto h : temperatures)
            gdi_engine::set_native_visible(h, expanded);
        SendMessageW(parent, settings_panel::layout_changed_message, 0, 0);
        InvalidateRect(panel, nullptr, FALSE);
    }

    void refresh_audio(bool refresh_devices) {
        updating = true;
        if (refresh_devices) {
            auto update = [&](HWND h, const auto &list, int index) {
                SendMessageW(h, CB_RESETCONTENT, 0, 0);
                for (auto &d : list)
                    append(h, d.name.c_str());
                select(h, index);
                EnableWindow(h, !list.empty());
            };
            update(output, audio.Devices(), audio.Selected());
            update(input, audio.Inputs(), audio.SelectedInput());
        }
        set(audio_format, audio_display::label(audio.Format()));
        auto v = audio.Read();
        if (GetCapture() != volume)
            slider(volume, v.volume);
        set(volume_value, percent(v.volume));
        set(mute, v.muted ? L"Activar sonido" : L"Silenciar audio");
        state_button(mute, v.muted ? gdi_engine::Glyph::VolumeMute : gdi_engine::Glyph::Volume,
                     v.volume < 0 ? -1
                     : v.muted    ? 1
                                  : 0);
        set(mic, v.mic < 0 ? L"Micrófono no disponible"
                 : v.mic   ? L"Micrófono activo"
                           : L"Micrófono silenciado");
        state_button(mic, gdi_engine::Glyph::Count, v.mic,
                     v.mic == 0 ? gdi_engine::predator_action_icon<dark_ui::PG::OsdMicMuted>
                                : gdi_engine::predator_action_icon<dark_ui::PG::OsdMicActive>);
        updating = false;
    }

    void refresh_night() {
        const int state = windows_toggles::night_state();
        set(night, state < 0 ? L"Luz nocturna no disponible"
                   : state   ? L"Desactivar luz nocturna"
                             : L"Activar luz nocturna");
        gdi_engine::ActionPresentation p;
        p.custom_glyph = gdi_engine::Glyph::NightLight;
        p.show_text = false;
        p.layout.icon_size = 18;
        p.layout.padding = 4;
        p.selected = state == 1;
        if (p.selected)
            p.icon_color = dark_ui::dark_mode ? RGB(242, 191, 97) : RGB(160, 101, 0);
        gdi_engine::set_action_presentation(night, p);
        gdi_engine::set_native_enabled(night, state >= 0);
    }

    void present_energy(int state) {
        energy_state = state;
        set(energy, state < 0 ? L"Ahorro de energía no disponible"
                    : state   ? L"Desactivar ahorro de energía"
                              : L"Activar ahorro de energía");
        gdi_engine::ActionPresentation p;
        p.custom_glyph = gdi_engine::Glyph::Leaf;
        p.show_text = false;
        p.layout.icon_size = 18;
        p.layout.padding = 4;
        p.selected = state == 1;
        if (p.selected)
            p.icon_color = gdi_engine::battery_status_ink(dark_ui::dark_mode);
        gdi_engine::set_action_presentation(energy, p);
        gdi_engine::set_native_enabled(energy, state >= 0 && energy_publish && energy_pending < 0);
    }

    void refresh_energy(bool final_check = false) {
        const int actual = windows_toggles::energy_preference();
        if (energy_pending >= 0 && (energy_saver_model::confirmed(energy_pending, actual) || final_check)) {
            const bool failed = !energy_saver_model::confirmed(energy_pending, actual);
            KillTimer(panel, energy_verify_timer);
            energy_pending = -1;
            energy_verify_due = 0;
            if (failed)
                ui_status::show(parent, L"No se pudo confirmar el cambio de ahorro de energía");
        }
        present_energy(actual);
    }

    void toggle_energy() {
        if (energy_pending >= 0)
            return;
        const int desired = energy_saver_model::next(windows_toggles::energy_preference());
        LONG status = 0;
        if (desired < 0 || !energy_publish) {
            refresh_energy();
            ui_status::show(parent, L"Ahorro de energía no disponible");
            return;
        }
        if (!windows_toggles::publish_energy(energy_publish, desired, status)) {
            refresh_energy();
            wchar_t error[96]{};
            swprintf_s(error, 96, L"No se pudo cambiar el ahorro de energía (NTSTATUS 0x%08lX)",
                       static_cast<unsigned long>(status));
            ui_status::show(parent, error);
            return;
        }
        energy_pending = desired;
        energy_verify_due = GetTickCount64() + 1500;
        refresh_energy();
        if (energy_pending >= 0 && !SetTimer(panel, energy_verify_timer, 1500, nullptr))
            refresh_energy(true);
    }

    void start_windows_toggles() {
        night_watch.open(panel, night_event_message, generation, HKEY_CURRENT_USER,
                         windows_toggles::state_key);
        refresh_night();
        energy_publish = windows_toggles::energy_writer();
        energy_watch.open(panel, energy_event_message, generation, HKEY_LOCAL_MACHINE,
                          windows_toggles::energy_key);
        energy_notify = RegisterPowerSettingNotification(panel, &windows_toggles::energy_status,
                                                         DEVICE_NOTIFY_WINDOW_HANDLE);
        refresh_energy();
    }

    void stop_windows_toggles() {
        night_watch.close();
        energy_watch.close();
        if (panel)
            KillTimer(panel, energy_verify_timer);
        energy_pending = -1;
        energy_verify_due = 0;
        energy_publish = nullptr;
        if (energy_notify) {
            UnregisterPowerSettingNotification(energy_notify);
            energy_notify = nullptr;
        }
    }

    void refresh_radios() {
        auto update = [&](HWND h, bool bluetooth) {
            int state = radios.Read(bluetooth);
            std::wstring text = bluetooth ? L"Bluetooth" : L"Wi-Fi";
            text += state == 1      ? L" activado"
                    : state == 0    ? L" desactivado"
                    : radios.Busy() ? L" consultando"
                                    : L" no disponible";
            set(h, text);
            gdi_engine::set_gdi_engine_tooltip(h, text.c_str());
            state_button(h,
                         bluetooth
                             ? (state == 0 ? gdi_engine::Glyph::BluetoothOff : gdi_engine::Glyph::Bluetooth)
                             : (state == 0 ? gdi_engine::Glyph::WifiOff : gdi_engine::Glyph::Wifi),
                         state);
            if (radios.Busy())
                EnableWindow(h, FALSE);
        };
        update(wifi, false);
        update(bt, true);
    }

    static DisplayResult read_display() {
        DisplayResult result;
        DISPLAY_DEVICEW dev{};
        dev.cb = sizeof(dev);
        for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dev, 0); ++i) {
            if (dev.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) {
                result.name = dev.DeviceName;
                break;
            }
            dev.cb = sizeof(dev);
        }
        if (result.name.empty())
            return result;
        DEVMODEW current{};
        current.dmSize = sizeof(current);
        if (!EnumDisplaySettingsW(result.name.c_str(), ENUM_CURRENT_SETTINGS, &current))
            return result;
        result.current = current.dmDisplayFrequency;
        std::set<unsigned> unique;
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        for (DWORD i = 0; EnumDisplaySettingsW(result.name.c_str(), i, &mode); ++i) {
            if (mode.dmPelsWidth == current.dmPelsWidth && mode.dmPelsHeight == current.dmPelsHeight &&
                mode.dmBitsPerPel == current.dmBitsPerPel && mode.dmDisplayFrequency > 1)
                unique.insert(mode.dmDisplayFrequency);
            mode.dmSize = sizeof(mode);
        }
        result.rates.assign(unique.begin(), unique.end());
        result.drr = SystemActions::ReadDynamicRefresh(result.name.c_str());
        return result;
    }

    void display_loading(bool on) {
        gdi_engine::ActionPresentation p;
        p.show_icon = false;
        p.loading = on;
        p.show_text = true;
        gdi_engine::set_action_presentation(frequency_loading, p);
        gdi_engine::set_native_visible(frequency, !on);
        gdi_engine::set_native_visible(frequency_loading, on);
    }

    void refresh_display(bool reopen = true, std::optional<unsigned> change = {}) {
        if (display_busy || display_worker.joinable() || !shown)
            return;
        display_busy = true;
        reopen_after_read = reopen;
        display_dirty = false;
        display_loading(true);
        auto target = panel;
        auto serial = generation;
        auto name = display_name;
        auto old_drr = dynamic_refresh;
        try {
            display_worker = std::thread([this, target, serial, name, old_drr, change] {
                DisplayResult result;
                bool failed = false;
                try {
                    if (change) {
                        if (*change == 0) {
                            failed = SystemActions::SetDynamicRefresh(name.c_str(), true) != ERROR_SUCCESS;
                        } else {
                            if (old_drr.enabled)
                                failed =
                                    SystemActions::SetDynamicRefresh(name.c_str(), false) != ERROR_SUCCESS;
                            if (!failed) {
                                DEVMODEW mode{};
                                mode.dmSize = sizeof(mode);
                                if (!EnumDisplaySettingsW(name.c_str(), ENUM_CURRENT_SETTINGS, &mode))
                                    failed = true;
                                else {
                                    mode.dmFields = DM_DISPLAYFREQUENCY;
                                    mode.dmDisplayFrequency = *change;
                                    failed = ChangeDisplaySettingsExW(name.c_str(), &mode, nullptr, CDS_TEST,
                                                                      nullptr) != DISP_CHANGE_SUCCESSFUL ||
                                             ChangeDisplaySettingsExW(name.c_str(), &mode, nullptr,
                                                                      CDS_UPDATEREGISTRY,
                                                                      nullptr) != DISP_CHANGE_SUCCESSFUL;
                                }
                            }
                        }
                    }
                    result = read_display();
                } catch (...) {
                    failed = true;
                }
                result.failed = failed;
                display_result = std::move(result);
                PostMessageW(target, display_done, serial, 0);
            });
        } catch (...) {
            display_busy = false;
            display_loading(false);
            throw;
        }
    }

    void finish_display(WPARAM serial) {
        if (display_worker.joinable())
            display_worker.join();
        display_busy = false;
        display_loading(false);
        if (!shown || serial != generation)
            return;
        display_dirty = false;
        auto result = std::move(display_result);
        rates = std::move(result.rates);
        display_name = std::move(result.name);
        dynamic_refresh = result.drr;
        updating = true;
        SendMessageW(frequency, CB_RESETCONTENT, 0, 0);
        int selected_index = -1;
        for (unsigned n : rates) {
            if (n == result.current)
                selected_index = static_cast<int>(SendMessageW(frequency, CB_GETCOUNT, 0, 0));
            append(frequency, (L"Frecuencia · " + std::to_wstring(n) + L" Hz").c_str());
        }
        if (dynamic_refresh.can_change || dynamic_refresh.enabled) {
            if (dynamic_refresh.enabled)
                selected_index = static_cast<int>(rates.size());
            append(frequency, L"Frecuencia dinámica (DRR)");
        }
        if (rates.empty() && !(dynamic_refresh.can_change || dynamic_refresh.enabled)) {
            append(frequency, L"Frecuencias no disponibles");
            selected_index = 0;
        }
        select(frequency, selected_index);
        updating = false;
        if (result.failed)
            ui_status::show(parent, L"No se pudo confirmar la frecuencia");
        if (reopen_after_read && (!rates.empty() || dynamic_refresh.enabled || dynamic_refresh.can_change)) {
            reopening_frequency = true;
            SendMessageW(frequency, CB_SHOWDROPDOWN, TRUE, 0);
            reopening_frequency = false;
        }
    }

    void request_brightness(bool read = false) {
        if (read && shown)
            brightness_read_pending = true;
        if (brightness_worker.joinable() ||
            (!brightness_model.pending && (!shown || !brightness_read_pending)))
            return;
        auto requested = brightness_model.take();
        if (!requested)
            brightness_read_pending = false;
        auto target = panel;
        auto serial = generation;
        auto monitor = brightness_target;
        DWORD delay = 0;
        if (requested) {
            const auto now = GetTickCount64();
            if (next_brightness_write > now)
                delay = static_cast<DWORD>(next_brightness_write - now);
            next_brightness_write = now + delay + 50;
        }
        try {
            brightness_worker = std::thread([this, requested, target, serial, delay, monitor] {
                int result = -1;
                BrightnessTarget discovery;
                try {
                    if (delay)
                        Sleep(delay);
                    predator::ComSession com;
                    if (requested)
                        result = write_brightness(monitor, *requested);
                    else {
                        discovery = discover_brightness();
                        result = discovery.current;
                    }
                } catch (const std::exception &e) {
                    OutputDebugStringA(e.what());
                } catch (...) {}
                brightness_discovery = std::move(discovery);
                brightness_result = result;
                brightness_write = requested.has_value();
                PostMessageW(target, brightness_done, serial, 0);
            });
        } catch (...) {
            if (requested)
                brightness_model.pending = requested;
            else
                brightness_read_pending = shown;
            OutputDebugStringW(L"Brightness worker creation failed\n");
        }
    }

    void show_brightness(int value) {
        slider(bright, value);
        set(bright_value, percent(value));
    }

    void brightness_event(unsigned value) {
        if (!shown || !brightness_ready ||
            !brightness_model.accept_event(value, brightness_worker.joinable(), GetCapture() == bright,
                                           GetTickCount64()))
            return;
        brightness_model.observed(value);
        show_brightness(static_cast<int>(value));
    }

    void finish_brightness(WPARAM serial) {
        if (brightness_worker.joinable())
            brightness_worker.join();
        if (brightness_write)
            brightness_model.completed(GetTickCount64());
        if (shown && serial == generation) {
            if (!brightness_write) {
                brightness_target = std::move(brightness_discovery);
                if (brightness_result >= 0 && !brightness_target.path.empty()) {
                    brightness_ready = true;
                    brightness_model.observed(static_cast<unsigned>(brightness_result));
                    show_brightness(brightness_result);
                    if (!brightness_event_attempted) {
                        brightness_event_attempted = true;
                        try {
                            brightness_events = std::make_unique<BrightnessEvents>(
                                panel, generation, brightness_target.instance);
                        } catch (const std::exception &e) {
                            OutputDebugStringA(e.what());
                        } catch (...) {}
                        // Only one event source. Use the power notification as a fallback, not a second read trigger.
                        if (!brightness_events)
                            brightness_notify = RegisterPowerSettingNotification(
                                panel, &brightness_event_guid, DEVICE_NOTIFY_WINDOW_HANDLE);
                    }
                } else {
                    brightness_ready = false;
                    show_brightness(-1);
                }
            } else if (brightness_result >= 0) {
                if (brightness_ready && !brightness_read_pending && !brightness_model.pending &&
                    GetCapture() != bright) {
                    brightness_model.observed(static_cast<unsigned>(brightness_result));
                    show_brightness(brightness_result);
                }
            }
            // A failed write is diagnostic-only: no header warning, rollback, retry or verification query.
        }
        request_brightness();
    }

    void request(bool force_battery = false) {
        if (!shown || worker.joinable())
            return;
        sample_active = true;
        const bool perf = expanded;
        auto target = panel;
        auto serial = generation;
        auto gpu = gpu_meter;
        auto perf_tag = perf_serial;
        worker = std::thread([this, perf, gpu, force_battery, target, serial, perf_tag] {
            Sample next;
            next.perf_tag = perf_tag;
            next.valid = GetSystemPowerStatus(&next.sys) != FALSE;
            try {
                predator::ComSession com;
                const auto now = GetTickCount64();
                const bool read_battery =
                    force_battery || !battery_tick || now - battery_tick >= 15000 ||
                    (next.valid && sample.valid && next.sys.ACLineStatus != sample.sys.ACLineStatus);
                next.source = sample.source;
                next.battery = sample.battery;
                if (sample_active && read_battery) {
                    next.source.reset();
                    try {
                        next.source = predator::profile_status().source;
                    } catch (...) {}
                    try {
                        next.battery = predator::read_battery_telemetry(false);
                    } catch (...) {
                        next.battery = {};
                    }
                    battery_tick = now;
                }
                if (perf && sample_active && performance_active && gpu) {
                    try {
                        next.gpu = gpu->Read();
                    } catch (...) {}
                    if (sample_active && performance_active) {
                        try {
                            next.sensors = predator::read_temperatures(true, &performance_active);
                        } catch (...) {}
                    }
                    next.performance = true;
                }
            } catch (...) {}
            sample = std::move(next);
            PostMessageW(target, sample_message, serial, 0);
        });
    }

    void metric(unsigned i, std::optional<unsigned> n) {
        set(metric_values[i], n ? percent(static_cast<int>(*n)) : L"—");
        SendMessageW(metric_bars[i], PBM_SETPOS, n.value_or(0), 0);
        EnableWindow(metric_bars[i], n.has_value());
    }

    void apply_sample() {
        if (worker.joinable())
            worker.join();
        if (!shown)
            return;
        auto &s = sample;
        const bool charge_known = s.valid && s.sys.BatteryLifePercent <= 100;
        set(battery, charge_known ? std::to_wstring(s.sys.BatteryLifePercent) + L" %" : L"—");
        SendMessageW(bar, PBM_SETPOS, charge_known ? s.sys.BatteryLifePercent : 0, 0);
        EnableWindow(bar, charge_known);
        set(battery_flow, s.battery.flow
                              ? (*s.battery.flow == predator::BatteryFlow::Charging      ? L"Cargando"
                                 : *s.battery.flow == predator::BatteryFlow::Discharging ? L"Descargando"
                                                                                         : L"En reposo")
                              : L"—");
        set(battery_detail, s.source                             ? predator::power_source_name(*s.source)
                            : s.valid && s.sys.ACLineStatus == 1 ? L"Conectado"
                            : s.valid && s.sys.ACLineStatus == 0 ? L"Batería"
                                                                 : L"Fuente —");
        if (s.battery.rate_mw) {
            wchar_t text[32]{};
            swprintf_s(text, L"%.1f W", std::abs(static_cast<double>(*s.battery.rate_mw)) / 1000.0);
            set(battery_rate, text);
        } else
            set(battery_rate, L"—");
        if (s.valid && s.sys.BatteryLifeTime != DWORD(-1)) {
            auto minutes = s.sys.BatteryLifeTime / 60;
            set(battery_time,
                std::to_wstring(minutes / 60) + L" h " + std::to_wstring(minutes % 60) + L" min restantes");
        } else
            set(battery_time, L"—");
        if (expanded && s.performance && s.perf_tag == perf_serial) {
            auto m = meter.Read();
            metric(0, m.cpu < 0 ? std::nullopt : std::optional<unsigned>(m.cpu));
            metric(1, s.gpu.utilization);
            metric(2, m.ram < 0 ? std::nullopt : std::optional<unsigned>(m.ram));
            metric(3, s.gpu.used && s.gpu.total ? gpu_telemetry::memory_percent(*s.gpu.used, *s.gpu.total)
                                                : std::nullopt);
            set(temperatures[0], L"CPU: " + temp(s.sensors.cpu_c));
            set(temperatures[1], L"GPU: " + temp(s.sensors.gpu_c));
            set(temperatures[2], L"Sistema: " + temp(s.sensors.auxiliary_c));
        }
    }

    void touch_state(unsigned state) {
        touch_enabled = state == 0 ? std::nullopt : std::optional<bool>(state == 2);
        set(touchpad, state == 2   ? L"Touchpad activo"
                      : state == 1 ? L"Touchpad bloqueado"
                                   : L"Touchpad sin confirmar");
        state_button(touchpad, gdi_engine::Glyph::Count,
                     state == 0   ? -1
                     : state == 2 ? 1
                                  : 0,
                     state == 1 ? gdi_engine::predator_action_icon<dark_ui::PG::OsdTouchpadDisabled>
                                : gdi_engine::predator_action_icon<dark_ui::PG::OsdTouchpadEnabled>);
        gdi_engine::set_gdi_engine_tooltip(touchpad, L"Indicador de touchpad · Fn+F10");
    }

    void initialize() {
        if (!shown)
            return;
        UpdateWindow(parent);
        UpdateWindow(panel);
        updating = true;
        SendMessageW(bright, TBM_SETLINESIZE, 0, 1);
        SendMessageW(bright, TBM_SETPAGESIZE, 0, 1);
        EnableWindow(bright, FALSE);
        select(projection, SystemActions::Projection());
        audio.Open(panel, audio_message, generation);
        refresh_audio(true);
        radios.Open(panel, radio_message, generation);
        refresh_radios();
        refresh_taskbar();
        start_windows_toggles();
        DWORD_PTR observed = 0;
        if (auto host = FindWindowW(predator_ipc::hotkeys_window, nullptr))
            SendMessageTimeoutW(host, predator_ipc::touchpad_get_message, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                                150, &observed);
        touch_state(static_cast<unsigned>(observed));
        meter.Reset();
        updating = false;
        request_brightness(true);
        request(true);
        SetTimer(panel, 1, expanded ? 2000 : 15000, nullptr);
    }

    void show(bool b) {
        if (!panel || shown == b)
            return;
        shown = b;
        if (b) {
            ++perf_serial;
            performance_active = expanded;
            if (expanded)
                gpu_meter = std::make_shared<gpu_telemetry::Meter>();
            ++generation;
            brightness_ready = false;
            EnableWindow(bright, FALSE);
            ShowWindow(panel, SW_SHOW);
            PostMessageW(panel, initialize_message, generation, 0);
        } else {
            sample_active = false;
            performance_active = false;
            gpu_meter.reset();
            KillTimer(panel, 1);
            stop_windows_toggles();
            if (brightness_notify) {
                UnregisterPowerSettingNotification(brightness_notify);
                brightness_notify = nullptr;
            }
            brightness_events.reset();
            brightness_event_attempted = false;
            SendMessageW(frequency, CB_SHOWDROPDOWN, FALSE, 0);
            brightness_read_pending = false;
            request_brightness();
            audio.Close();
            radios.Close();
            ShowWindow(panel, SW_HIDE);
        }
    }

    ~Panel() {
        stop_windows_toggles();
        sample_active = false;
        performance_active = false;
        if (worker.joinable())
            worker.join();
        if (display_worker.joinable())
            display_worker.join();
        if (brightness_worker.joinable())
            brightness_worker.join();
        if (brightness_model.pending) {
            try {
                auto last = brightness_model.take();
                auto monitor = brightness_target;
                std::thread drain([last, monitor] {
                    try {
                        predator::ComSession com;
                        write_brightness(monitor, *last);
                    } catch (...) {}
                });
                drain.join();
            } catch (...) {}
        }
        if (brightness_notify)
            UnregisterPowerSettingNotification(brightness_notify);
        brightness_events.reset();
        gpu_meter.reset();
        audio.Close();
        radios.Close();
        Radios::Shutdown();
    }

    static void power_icon(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
        gdi_engine::draw(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, r.right - r.left,
                         gdi_engine::Glyph::Power, ink, paper);
    }

    // Use Explorer's native auto-hide setting, not window hiding or registry edits.
    static APPBARDATA taskbar_data() noexcept {
        APPBARDATA data{};
        data.cbSize = static_cast<DWORD>(sizeof(data));
        data.hWnd = FindWindowW(L"Shell_TrayWnd", nullptr);
        return data;
    }

    static int taskbar_state(APPBARDATA &data) noexcept {
        return data.hWnd ? ((SHAppBarMessage(ABM_GETSTATE, &data) & ABS_AUTOHIDE) ? 1 : 0) : -1;
    }

    void present_taskbar(int state) {
        const wchar_t *text = state < 0    ? L"Barra de tareas no disponible"
                              : state == 1 ? L"Mostrar siempre la barra de tareas"
                                           : L"Ocultar automáticamente la barra de tareas";
        set(taskbar, text);
        gdi_engine::set_gdi_engine_tooltip(taskbar, text);
        state_button(taskbar, state == 1 ? gdi_engine::Glyph::TaskbarHide : gdi_engine::Glyph::Taskbar,
                     state);
    }

    void refresh_taskbar() {
        auto data = taskbar_data();
        present_taskbar(taskbar_state(data));
    }

    void toggle_taskbar() {
        auto data = taskbar_data();
        const int state = taskbar_state(data);
        if (state < 0) {
            present_taskbar(state);
            return;
        }
        // Windows 7+ always keeps the taskbar on top. ABM_SETSTATE returns TRUE
        // even on failure, so verify actual state once after this explicit click.
        data.lParam = ABS_ALWAYSONTOP | (state == 0 ? ABS_AUTOHIDE : 0);
        SHAppBarMessage(ABM_SETSTATE, &data);
        data = taskbar_data();
        const int observed = taskbar_state(data);
        present_taskbar(observed);
        if (observed != 1 - state)
            OutputDebugStringW(L"Taskbar auto-hide change not confirmed\n");
    }

    void power_menu() {
        const gdi_engine::PopupItem items[] = {
            {1, L"Suspender", true, false,
             [](HDC dc, RECT r, COLORREF ink, COLORREF paper) {
                 gdi_engine::draw_list_glyph(dc, gdi_engine::ListGlyph::Moon, r, ink, paper);
             }},
            {2, L"Apagar", true, false, power_icon},
            {3, L"Reiniciar", true, false, [](HDC dc, RECT r, COLORREF ink, COLORREF paper) {
                 gdi_engine::draw_list_glyph(dc, gdi_engine::ListGlyph::Refresh, r, ink, paper);
             }}};
        auto n = gdi_engine::popup_menu(power, items, 3, true);
        if (!n)
            return;
        // S0 low-power idle is not S3: SetSuspendState may reject it with Win32 50.
        // Request screen-off through the native window path; Windows manages S0 entry.
        // A successful post is not proof that the system reached low-power idle.
        if (n == 1) {
            SYSTEM_POWER_CAPABILITIES caps{};
            if (GetPwrCapabilities(&caps) && caps.AoAc) {
                HWND root = GetAncestor(parent, GA_ROOT);
                if (!root || !PostMessageW(root, WM_SYSCOMMAND, SC_MONITORPOWER, 2))
                    ui_status::show(parent, L"No se pudo solicitar espera moderna (S0).");
                else
                    OutputDebugStringW(
                        L"PredatorNative: requested S0 screen-off; entry managed by Windows\n");
                return;
            }
        }
        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
            ui_status::show(parent, L"No se pudo obtener permiso de apagado.");
            return;
        }
        TOKEN_PRIVILEGES tp{}, previous{};
        DWORD size = sizeof(previous);
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        bool allowed = LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid) != FALSE;
        if (allowed) {
            SetLastError(ERROR_SUCCESS);
            allowed = AdjustTokenPrivileges(token, FALSE, &tp, sizeof(previous), &previous, &size) &&
                      GetLastError() == ERROR_SUCCESS;
        }
        BOOL ok = FALSE;
        DWORD error = allowed ? ERROR_SUCCESS : GetLastError();
        if (allowed) {
            SetLastError(ERROR_SUCCESS);
            ok = n == 1 ? SetSuspendState(FALSE, FALSE, FALSE)
                        : ExitWindowsEx(n == 2 ? EWX_POWEROFF : EWX_REBOOT,
                                        SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_FLAG_PLANNED);
            error = ok ? ERROR_SUCCESS : GetLastError();
            if (previous.PrivilegeCount)
                AdjustTokenPrivileges(token, FALSE, &previous, 0, nullptr, nullptr);
        }
        CloseHandle(token);
        if (!ok) {
            auto text = std::wstring(n == 1 ? L"No se pudo suspender"
                                            : L"No se pudo iniciar la operación de energía") +
                        L" (Win32 " + std::to_wstring(error) + L").";
            ui_status::show(parent, text.c_str());
        }
    }

    void command(int id, int code) {
        if (updating || !shown)
            return;
        if (id == hz_id && code == CBN_DROPDOWN) {
            if (!reopening_frequency) {
                SendMessageW(frequency, CB_SHOWDROPDOWN, FALSE, 0);
                PostMessageW(panel, WM_APP + 113, 0, 0);
            }
            return;
        }
        if (code == BN_CLICKED) {
            if (id == wifi_id || id == bt_id) {
                radios.Toggle(id == bt_id);
                refresh_radios();
            } else if (id == mic_id) {
                auto v = audio.Read();
                if (v.mic >= 0 && FAILED(audio.Mic(v.mic == 0)))
                    ui_status::show(parent, L"No se pudo cambiar el micrófono");
                refresh_audio(false);
            } else if (id == touch_id) {
                return;
            } // Indicator only; Fn+F10 owns the hardware state.
            else if (id == taskbar_id)
                toggle_taskbar();
            else if (id == night_id) {
                if (!windows_toggles::toggle_night())
                    ui_status::show(parent, L"No se pudo cambiar la luz nocturna");
                refresh_night();
            } else if (id == energy_id)
                toggle_energy();
            else if (id == power_id)
                power_menu();
            else if (id == mute_id) {
                if (FAILED(audio.Mute(!audio.Read().muted)))
                    ui_status::show(parent, L"No se pudo cambiar el audio");
                refresh_audio(false);
            } else if (id == audio_advanced_id) {
                advanced_audio::show(audio_advanced, font);
                audio.RefreshFormat();
                refresh_audio(true);
            } else if (id == devices_id) {
                devices_panel::show(devices, audio, font);
                refresh_audio(true);
            } else if (id == performance_id) {
                expanded = !expanded;
                ++perf_serial;
                performance_active = expanded;
                if (expanded) {
                    gpu_meter = std::make_shared<gpu_telemetry::Meter>();
                    for (unsigned i = 0; i < 4; ++i)
                        metric(i, {});
                    for (auto t : temperatures)
                        set(t, L"—");
                } else
                    gpu_meter.reset();
                meter.Reset();
                layout();
                KillTimer(panel, 1);
                SetTimer(panel, 1, expanded ? 2000 : 15000, nullptr);
                if (expanded)
                    request();
            }
        }
        if (code == CBN_SELCHANGE) {
            int index = -1;
            if (id == project_id) {
                if (SystemActions::SetProjection(selected(projection)) != ERROR_SUCCESS)
                    ui_status::show(parent, L"Proyección no disponible");
                display_dirty = true;
            } else if (id == hz_id) {
                index = selected(frequency);
                if (display_dirty) {
                    refresh_display();
                    return;
                }
                if (index >= 0 && static_cast<size_t>(index) < rates.size())
                    refresh_display(false, rates[index]);
                else if (index >= 0 && static_cast<size_t>(index) == rates.size() &&
                         (dynamic_refresh.can_change || dynamic_refresh.enabled))
                    refresh_display(false, 0u);
            } else if (id == output_id || id == input_id) {
                auto hr =
                    id == output_id ? audio.Select(selected(output)) : audio.SelectInput(selected(input));
                if (FAILED(hr))
                    ui_status::show(parent, L"No se pudo seleccionar el dispositivo");
                refresh_audio(true);
            }
        }
    }

    void scroll(HWND h, int code) {
        if (!shown || updating)
            return;
        int value = static_cast<int>(SendMessageW(h, TBM_GETPOS, 0, 0));
        if (h == volume) {
            set(volume_value, percent(value));
            if (FAILED(audio.Volume(value)))
                refresh_audio(false);
        } else if (h == bright && brightness_ready) {
            set(bright_value, percent(value));
            if (code == TB_THUMBTRACK || code == TB_ENDTRACK || code == TB_THUMBPOSITION ||
                code == TB_LINEUP || code == TB_LINEDOWN || code == TB_PAGEUP || code == TB_PAGEDOWN ||
                code == TB_TOP || code == TB_BOTTOM) {
                if (brightness_model.submit(static_cast<unsigned>(value)))
                    request_brightness();
            }
        }
    }

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        if (m == WM_NCCREATE) {
            auto c = reinterpret_cast<CREATESTRUCTW *>(l);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(c->lpCreateParams));
        }
        auto self = reinterpret_cast<Panel *>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (!self)
            return DefWindowProcW(h, m, w, l);
        try {
            switch (m) {
            case WM_ERASEBKGND:
                return dark_ui::erase(h, w);
            case WM_PAINT: {
                gdi_engine::PaintScope ps(h);
                gdi_engine::paint_frame(h, ps.dc(), [&](HDC dc) {
                    auto p = [&](int n) { return self->px(n); };
                    auto theme = gdi_engine::theme_for_window(h);
                    auto rect = [&](int a, int b, int c, int d) { return RECT{p(a), p(b), p(c), p(d)}; };
                    for (RECT r : {rect(16, 0, 602, 100), rect(16, card_top, 305, card_bottom),
                                   rect(313, card_top, 602, card_bottom)})
                        gdi_engine::DrawContext(dc, self->dpi, theme).panel(r, 8);
                    auto glyph = [&](int x, int y, gdi_engine::Glyph g, COLORREF color = CLR_INVALID) {
                        gdi_engine::draw(dc, p(x), p(y), p(16), g, color == CLR_INVALID ? theme.text : color,
                                         theme.surface);
                    };
                    auto pred = [&](int x, int y, dark_ui::PG g, COLORREF color = CLR_INVALID) {
                        gdi_engine::draw_predator(dc, p(x), p(y), p(16), g,
                                                  color == CLR_INVALID ? theme.text : color, theme.surface);
                    };
                    const auto green = gdi_engine::battery_status_ink(dark_ui::dark_mode);
                    pred(48, 31, dark_ui::PG::ExtraBatteryLevel, green);
                    pred(34, 82, dark_ui::PG::ActionBattery, theme.muted);
                    pred(37, card_top + 18, dark_ui::PG::ModuleLighting);
                    pred(37, slider_y + 13, dark_ui::PG::ModuleLighting, theme.muted);
                    pred(282, slider_y + 13, dark_ui::PG::ModuleLighting);
                    gdi_engine::draw_ui_glyph(dc, p(335), p(card_top + 18), p(16), gdi_engine::Glyph::Volume,
                                              theme.text, theme.surface);
                    glyph(37, combo_y + 15, gdi_engine::Glyph::System);
                    glyph(335, combo_y + 15, gdi_engine::Glyph::System);
                    pred(335, combo2_y + 15, dark_ui::PG::OsdMicActive);
                    if (self->expanded) {
                        gdi_engine::DrawContext(dc, self->dpi, theme)
                            .panel(rect(16, metrics_y - gap, 602, self->height() - gap), 8);
                        pred(38, metrics_y + 10, dark_ui::PG::PowerCpu);
                        pred(324, metrics_y + 10, dark_ui::PG::PowerGpu);
                        glyph(38, metrics2_y + 10, gdi_engine::Glyph::Memory);
                        glyph(324, metrics2_y + 10, gdi_engine::Glyph::Memory);
                        auto text = [&](const wchar_t *str, RECT r) {
                            gdi_engine::DrawContext(dc, self->dpi, theme)
                                .text(r, str, self->font, theme.text,
                                      DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
                        };
                        text(L"CPU", rect(53, metrics_y, 150, metrics_y + 22));
                        text(L"GPU", rect(339, metrics_y, 438, metrics_y + 22));
                        text(L"RAM", rect(53, metrics2_y, 150, metrics2_y + 22));
                        text(L"VRAM", rect(339, metrics2_y, 438, metrics2_y + 22));
                        gdi_engine::fill(dc, rect(29, temps_y - gap - 1, 588, temps_y - gap), theme.border);
                        glyph(39, temps_y + 12, gdi_engine::Glyph::Temperature,
                              gdi_engine::thermal_icon_palette.cpu);
                        glyph(230, temps_y + 12, gdi_engine::Glyph::Temperature,
                              gdi_engine::thermal_icon_palette.gpu);
                        glyph(419, temps_y + 12, gdi_engine::Glyph::Temperature,
                              gdi_engine::thermal_icon_palette.system);
                    }
                });
                return 0;
            }
            case WM_CTLCOLORSTATIC: {
                auto child = reinterpret_cast<HWND>(l);
                auto dc = reinterpret_cast<HDC>(w);
                auto theme = gdi_engine::theme_for_window(h);
                auto palette = gdi_engine::thermal_label_palette(dark_ui::dark_mode);
                COLORREF temp_color[] = {palette.cpu, palette.gpu, palette.system};
                COLORREF ink = CLR_INVALID;
                for (unsigned i = 0; i < 3; ++i)
                    if (child == self->temperatures[i])
                        ink = temp_color[i];
                if (child == self->battery_flow || child == self->battery_detail ||
                    child == self->battery_rate || child == self->battery_time || child == self->audio_format)
                    ink = theme.muted;
                return gdi_engine::native_control_colors(m, dc, child, theme.surface, ink);
            }
            case WM_CTLCOLORBTN:
            case WM_CTLCOLOREDIT:
            case WM_CTLCOLORLISTBOX:
                return dark_ui::colors(m, w, l);
            case WM_COMMAND:
                self->command(LOWORD(w), HIWORD(w));
                return 0;
            case WM_HSCROLL:
                self->scroll(reinterpret_cast<HWND>(l), LOWORD(w));
                return 0;
            case WM_TIMER:
                if (w == 1) {
                    self->request();
                    if (!FindWindowW(predator_ipc::hotkeys_window, nullptr)) {
                        self->refresh_audio(false);
                        self->touch_pending = false;
                        self->touch_state(0);
                    }
                } else if (w == energy_verify_timer) {
                    if (self->shown && self->energy_pending >= 0 &&
                        GetTickCount64() >= self->energy_verify_due)
                        self->refresh_energy(true);
                }
                return 0;
            case WM_APP + 113:
                if (self->shown)
                    self->refresh_display();
                return 0;
            case display_done:
                self->finish_display(w);
                return 0;
            case brightness_done:
                self->finish_brightness(w);
                return 0;
            case brightness_event_message:
                if (self->shown && w == self->generation)
                    self->brightness_event(static_cast<unsigned>(l));
                return 0;
            case initialize_message:
                if (self->shown && w == self->generation)
                    self->initialize();
                return 0;
            case night_event_message:
                if (self->shown && w == self->generation) {
                    if (!self->night_watch.arm())
                        self->night_watch.close();
                    self->refresh_night();
                }
                return 0;
            case energy_event_message:
                if (self->shown && w == self->generation) {
                    if (!self->energy_watch.arm())
                        self->energy_watch.close();
                    self->refresh_energy();
                }
                return 0;
            case WM_POWERBROADCAST:
                if (w == PBT_POWERSETTINGCHANGE && l) {
                    auto setting = reinterpret_cast<const POWERBROADCAST_SETTING *>(l);
                    if (self->shown && self->energy_notify &&
                        IsEqualGUID(setting->PowerSetting, windows_toggles::energy_status) &&
                        setting->DataLength == sizeof(DWORD)) {
                        self->refresh_energy();
                    }
                    if (self->brightness_notify &&
                        IsEqualGUID(setting->PowerSetting, brightness_event_guid)) {
                        DWORD value = 101;
                        if (setting->DataLength == sizeof(DWORD))
                            std::memcpy(&value, setting->Data, sizeof(value));
                        else if (setting->DataLength == 1)
                            value = setting->Data[0];
                        self->brightness_event(value);
                    }
                }
                return TRUE;
            case audio_message:
                if (self->shown && w == self->generation) {
                    if (l == 1)
                        self->audio.RefreshDevices();
                    else if (l == 2)
                        self->audio.RefreshFormat();
                    self->refresh_audio(l == 1);
                }
                return 0;
            case radio_message:
                if (self->shown && w == self->generation) {
                    self->refresh_radios();
                    if (FAILED(self->radios.Error()))
                        ui_status::show(self->parent, L"Radio no disponible");
                }
                return 0;

            case sample_message:
                if (w == self->generation && self->shown)
                    self->apply_sample();
                else {
                    if (self->worker.joinable())
                        self->worker.join();
                    if (self->shown)
                        self->request(true);
                }
                return 0;
            }
        } catch (...) {
            ui_status::show(self->parent, L"Control no disponible");
            return 0;
        }
        return DefWindowProcW(h, m, w, l);
    }
};
}
