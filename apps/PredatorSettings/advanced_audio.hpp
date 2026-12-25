#pragma once
#ifdef PREDATOR_NEXUS_SHARED
#include <controls/AdvancedAudio.hpp>
#include <nexus/ui/advanced_audio.hpp>
namespace advanced_audio {
inline void show(HWND anchor,HFONT font){nexus::ui::advanced_audio::show<Provider>(anchor,font);}
}
#else
// MTA session lifetime is scoped to the popup. The UI never uses a COM session
// pointer; callbacks post changes to the worker, which publishes immutable values.
#include <GDINativeHost.hpp>
#include <GDIComposite.hpp>
#include <GDIResources.hpp>
#include "audio_visual_model.hpp"
#include "spatial_audio.hpp"
#include "audio_display_model.hpp"
#include <GDIDialog.hpp>
#include <GDIPopup.hpp>
#include <GDIScrollBar.hpp>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <wrl/client.h>
#include <shellapi.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <memory>
#include <map>
#include <vector>
#include <cmath>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>
#include <cwchar>

namespace advanced_audio {
using Microsoft::WRL::ComPtr;

struct Value {
    std::wstring id, name, path, stable;
    int volume = -1;
    bool muted = false, stale = false;
};

struct Snapshot {
    std::vector<Value> sessions;
    int microphone = -1;
    bool error = false;
    spatial_audio::View spatial;
    unsigned spatial_completed = 0;
    std::wstring spatial_error, visual_endpoint;
};

struct Command {
    std::wstring id;
    int value;
    bool mute = false;
    unsigned spatial_request = 0;
    spatial_audio::GuidBytes target{};
}; // empty id = input endpoint volume

inline constexpr UINT update_message = WM_APP + 195;

struct Signal {
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, nullptr),
           wake = CreateEventW(nullptr, FALSE, FALSE, nullptr),
           ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::mutex mutex;
    std::vector<Command> commands;
    std::vector<ComPtr<IAudioSessionControl>> incoming;
    Snapshot current;
    std::atomic<bool> rebind{false}, session_rebind{false}, posted{false}, spatial_dirty{true};
    std::atomic<unsigned> epoch{0};
    std::atomic<HWND> receiver{nullptr};

    ~Signal() {
        if (stop)
            CloseHandle(stop);
        if (wake)
            CloseHandle(wake);
        if (ready)
            CloseHandle(ready);
    }

    bool valid() const noexcept {
        return stop && wake && ready;
    }

    void notify() noexcept {
        if (wake)
            SetEvent(wake);
    }

    void publish(Snapshot s) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            current = std::move(s);
        }
        SetEvent(ready);
        auto h = receiver.load();
        if (h && !posted.exchange(true) && !PostMessageW(h, update_message, 0, 0))
            posted = false;
    }

    Snapshot snapshot() {
        posted = false;
        std::lock_guard<std::mutex> lock(mutex);
        return current;
    }

    void command(Command c) {
        std::lock_guard<std::mutex> lock(
            mutex); // coalesce adjacent writes to the same field without delaying drag
        if (!c.spatial_request && !commands.empty() && !commands.back().spatial_request &&
            commands.back().id == c.id && commands.back().mute == c.mute)
            commands.back() = std::move(c);
        else
            commands.push_back(std::move(c));
        notify();
    }
};

class Callback final : public IAudioSessionNotification,
                       public IAudioSessionEvents,
                       public IAudioEndpointVolumeCallback,
                       public IMMNotificationClient {
    std::atomic<ULONG> refs{1};
    std::shared_ptr<Signal> sig;
    unsigned epoch = 0;

    bool current() const noexcept {
        return !epoch || sig->epoch.load() == epoch;
    }

    HRESULT changed() noexcept {
        if (current())
            sig->notify();
        return S_OK;
    }

    HRESULT device() noexcept {
        sig->rebind = true;
        return changed();
    }

public:
    explicit Callback(std::shared_ptr<Signal> s, unsigned e = 0) : sig(std::move(s)), epoch(e) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **p) override {
        if (!p)
            return E_POINTER;
        *p = nullptr;
        if (iid == IID_IUnknown || iid == __uuidof(IAudioSessionNotification))
            *p = static_cast<IAudioSessionNotification *>(this);
        else if (iid == __uuidof(IAudioSessionEvents))
            *p = static_cast<IAudioSessionEvents *>(this);
        else if (iid == __uuidof(IAudioEndpointVolumeCallback))
            *p = static_cast<IAudioEndpointVolumeCallback *>(this);
        else if (iid == __uuidof(IMMNotificationClient))
            *p = static_cast<IMMNotificationClient *>(this);
        else
            return E_NOINTERFACE;
        AddRef();
        return S_OK;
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

    HRESULT STDMETHODCALLTYPE OnSessionCreated(IAudioSessionControl *s) override {
        if (!s)
            return E_POINTER;
        try {
            std::lock_guard<std::mutex> lock(sig->mutex);
            if (current())
                sig->incoming.emplace_back(s);
        } catch (...) {
            return E_OUTOFMEMORY;
        }
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnDisplayNameChanged(LPCWSTR, LPCGUID) override {
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnIconPathChanged(LPCWSTR, LPCGUID) override {
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnSimpleVolumeChanged(float, BOOL, LPCGUID) override {
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnChannelVolumeChanged(DWORD, float[], DWORD, LPCGUID) override {
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnGroupingParamChanged(LPCGUID, LPCGUID) override {
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnStateChanged(AudioSessionState) override {
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnSessionDisconnected(AudioSessionDisconnectReason reason) override {
        if (current() &&
            (reason == DisconnectReasonFormatChanged || reason == DisconnectReasonDeviceRemoval ||
             reason == DisconnectReasonServerShutdown))
            sig->session_rebind = true;
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override {
        return changed();
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override {
        return device();
    }

    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override {
        return device();
    }

    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override {
        return device();
    }

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override {
        return device();
    }

    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override {
        sig->spatial_dirty = true;
        return changed();
    }
};

inline std::wstring string_take(LPWSTR p) {
    struct Guard {
        LPWSTR p;

        ~Guard() {
            CoTaskMemFree(p);
        }
    } guard{p};

    return p ? p : L"";
}

inline std::wstring process_path(DWORD pid) {
    if (!pid)
        return {};
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h)
        return {};
    wchar_t b[32768]{};
    DWORD n = 32768;
    BOOL ok = QueryFullProcessImageNameW(h, 0, b, &n);
    CloseHandle(h);
    return ok ? std::wstring(b, n) : L"";
}

inline int percent(float f) noexcept {
    return static_cast<int>(std::lround((std::clamp)(f, 0.f, 1.f) * 100));
}

struct Entry {
    ComPtr<IAudioSessionControl2> control;
    ComPtr<ISimpleAudioVolume> volume;
    bool registered = false;
    std::wstring path, stable;
};

class Worker {
    std::shared_ptr<Signal> sig_;
    std::thread thread_;

    struct Context {
        std::shared_ptr<Signal> sig;
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioEndpointVolume> input;
        ComPtr<Callback> cb, session_cb;
        std::map<std::wstring, Entry> entries;
        spatial_audio::Controller spatial;
        spatial_audio::View spatial_view;
        unsigned spatial_completed = 0;
        std::wstring render_endpoint, spatial_error;
        std::vector<Value> displayed;
        ULONGLONG recover_until = 0;
        bool device_notify = false, session_notify = false, input_notify = false;

        explicit Context(std::shared_ptr<Signal> s) : sig(std::move(s)) {}

        void clear_endpoints() {
            ++sig->epoch; // invalidate callbacks from the old session manager before unregistering
            if (manager && session_notify)
                manager->UnregisterSessionNotification(session_cb.Get());
            if (input && input_notify)
                input->UnregisterControlChangeNotify(cb.Get());
            session_notify = input_notify = false;
            for (auto &a : entries)
                if (a.second.registered)
                    a.second.control->UnregisterAudioSessionNotification(session_cb.Get());
            entries.clear();
            manager.Reset();
            session_cb.Reset();
            input.Reset();
        }

        ~Context() {
            clear_endpoints();
            if (enumerator && device_notify)
                enumerator->UnregisterEndpointNotificationCallback(cb.Get());
            std::lock_guard<std::mutex> lock(sig->mutex);
            sig->incoming.clear();
        }

        void add(IAudioSessionControl *control) {
            if (!control)
                return;
            Entry e;
            if (FAILED(control->QueryInterface(IID_PPV_ARGS(e.control.GetAddressOf()))) ||
                FAILED(control->QueryInterface(IID_PPV_ARGS(e.volume.GetAddressOf()))))
                return;
            LPWSTR raw = nullptr;
            if (FAILED(e.control->GetSessionInstanceIdentifier(&raw)))
                return;
            auto id = string_take(raw);
            if (id.empty() || entries.count(id))
                return;
            AudioSessionState state{};
            if (FAILED(e.control->GetState(&state)) || state == AudioSessionStateExpired)
                return;
            DWORD pid = 0;
            if (SUCCEEDED(e.control->GetProcessId(&pid)))
                e.path = process_path(pid);
            raw = nullptr;
            if (SUCCEEDED(e.control->GetSessionIdentifier(&raw)))
                e.stable = string_take(raw);
            e.registered = SUCCEEDED(e.control->RegisterAudioSessionNotification(session_cb.Get()));
            try {
                entries.emplace(std::move(id), std::move(e));
            } catch (...) {
                if (e.registered && e.control)
                    e.control->UnregisterAudioSessionNotification(session_cb.Get());
                throw;
            }
        }

        void bind(bool recover = false) {
            clear_endpoints();
            {
                std::lock_guard<std::mutex> lock(sig->mutex);
                sig->incoming.clear();
            }
            ComPtr<IMMDevice> dev;
            if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, dev.GetAddressOf())) &&
                SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr,
                                        reinterpret_cast<void **>(input.GetAddressOf()))))
                input_notify = SUCCEEDED(input->RegisterControlChangeNotify(cb.Get()));
            dev.Reset();
            std::wstring endpoint;
            if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, dev.GetAddressOf())) &&
                dev) {
                LPWSTR raw = nullptr;
                if (SUCCEEDED(dev->GetId(&raw)))
                    endpoint = string_take(raw);
            }
            if (recover && !recover_until && !render_endpoint.empty())
                recover_until = GetTickCount64() + 3000;
            // A temporary missing endpoint during a pipeline reset is not a device switch.
            if (endpoint != render_endpoint && (!endpoint.empty() || !recover_until)) {
                displayed.clear();
                recover_until = 0;
                render_endpoint = endpoint;
            }
            spatial.bind(std::move(endpoint));
            sig->spatial_dirty = true;
            if (!dev || FAILED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, nullptr,
                                             reinterpret_cast<void **>(manager.GetAddressOf()))))
                return;
            // Register before enumeration; GetCount enables delivery of session creation notifications.
            session_cb.Attach(new Callback(sig, sig->epoch.load()));
            session_notify = SUCCEEDED(manager->RegisterSessionNotification(session_cb.Get()));
            enumerate_sessions();
        }

        void prune_sessions() {
            for (auto i = entries.begin(); i != entries.end();) {
                AudioSessionState state{};
                float f = 0;
                BOOL muted = FALSE;
                auto &e = i->second;
                if (FAILED(e.control->GetState(&state)) || state == AudioSessionStateExpired ||
                    FAILED(e.volume->GetMasterVolume(&f)) || FAILED(e.volume->GetMute(&muted))) {
                    if (e.registered)
                        e.control->UnregisterAudioSessionNotification(session_cb.Get());
                    i = entries.erase(i);
                } else
                    ++i;
            }
        }

        void enumerate_sessions() {
            if (!manager)
                return;
            ComPtr<IAudioSessionEnumerator> list;
            int n = 0;
            if (SUCCEEDED(manager->GetSessionEnumerator(list.GetAddressOf())) &&
                SUCCEEDED(list->GetCount(&n)))
                for (int i = 0; i < n; ++i) {
                    ComPtr<IAudioSessionControl> c;
                    if (SUCCEEDED(list->GetSession(i, c.GetAddressOf())))
                        add(c.Get());
                }
        }

        void apply(const Command &c) {
            if (c.spatial_request) {
                ComPtr<IMMDevice> dev;
                LPWSTR raw = nullptr;
                std::wstring current;
                if (SUCCEEDED(
                        enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, dev.GetAddressOf())) &&
                    dev && SUCCEEDED(dev->GetId(&raw)))
                    current = string_take(raw);
                spatial.bind(std::move(current));
                spatial.select(c.id, c.target);
                spatial_completed = c.spatial_request;
                spatial_view = spatial.refresh();
                spatial_error = spatial_view.status;
                // Recreate the session manager after Windows rebuilds the audio pipeline.
                // Keep prior rows only for this endpoint and a bounded recovery window.
                if (render_endpoint == c.id)
                    recover_until = GetTickCount64() + 3000;
                sig->session_rebind.exchange(false);
                bind(true);
                return;
            }
            if (c.id.empty()) {
                if (input && !c.mute)
                    input->SetMasterVolumeLevelScalar((std::clamp)(c.value, 0, 100) / 100.f, nullptr);
                return;
            }
            auto i = entries.find(c.id);
            if (i == entries.end())
                return;
            if (c.mute)
                i->second.volume->SetMute(c.value != 0, nullptr);
            else
                i->second.volume->SetMasterVolume((std::clamp)(c.value, 0, 100) / 100.f, nullptr);
        }

        void publish() {
            Snapshot s;
            if (sig->spatial_dirty.exchange(false))
                spatial_view = spatial.refresh();
            s.spatial = spatial_view;
            s.spatial_completed = spatial_completed;
            s.spatial_error = spatial_error;
            s.visual_endpoint = render_endpoint;
            float f = 0;
            if (input && SUCCEEDED(input->GetMasterVolumeLevelScalar(&f)))
                s.microphone = percent(f);
            s.error = !manager && !input;
            for (auto i = entries.begin(); i != entries.end();) {
                auto &e = i->second;
                AudioSessionState state{};
                if (FAILED(e.control->GetState(&state)) || state == AudioSessionStateExpired) {
                    if (e.registered)
                        e.control->UnregisterAudioSessionNotification(session_cb.Get());
                    i = entries.erase(i);
                    continue;
                }
                Value v;
                v.id = i->first;
                v.path = e.path;
                v.stable = e.stable;
                LPWSTR raw = nullptr;
                if (e.control->IsSystemSoundsSession() == S_OK) {
                    v.name = L"Sonidos del sistema";
                    v.path.clear();
                } else {
                    if (SUCCEEDED(e.control->GetDisplayName(&raw)))
                        v.name = string_take(raw);
                    if (v.name.empty() || v.name.front() == L'@') {
                        auto n = v.path.find_last_of(L"\\/");
                        v.name = v.path.empty() ? L"Aplicación de audio"
                                                : v.path.substr(n == std::wstring::npos ? 0 : n + 1);
                    }
                }
                BOOL muted = FALSE;
                if (FAILED(e.volume->GetMasterVolume(&f)) || FAILED(e.volume->GetMute(&muted))) {
                    if (e.registered)
                        e.control->UnregisterAudioSessionNotification(session_cb.Get());
                    i = entries.erase(i);
                    continue;
                }
                v.volume = percent(f);
                v.muted = muted != FALSE;
                s.sessions.push_back(std::move(v));
                ++i;
            }
            std::sort(s.sessions.begin(), s.sessions.end(), [](const Value &a, const Value &b) {
                return a.name < b.name || (a.name == b.name && a.id < b.id);
            });
            s.sessions = audio_display::reconcile(displayed, std::move(s.sessions), recover_until != 0);
            displayed = s.sessions;
            sig->publish(std::move(s));
        }

        void run() {
            cb.Attach(new Callback(sig));
            if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                        IID_PPV_ARGS(enumerator.GetAddressOf()))))
                throw std::runtime_error("MMDeviceEnumerator");
            device_notify = SUCCEEDED(enumerator->RegisterEndpointNotificationCallback(cb.Get()));
            bind();
            publish();
            HANDLE events[] = {sig->stop, sig->wake};
            for (;;) {
                auto now = GetTickCount64();
                DWORD timeout = recover_until
                                    ? static_cast<DWORD>(recover_until > now ? recover_until - now : 0)
                                    : INFINITE;
                auto wait = WaitForMultipleObjects(2, events, FALSE, timeout);
                if (wait != WAIT_OBJECT_0 && wait != WAIT_OBJECT_0 + 1 && wait != WAIT_TIMEOUT)
                    break;
                const bool stopping = wait == WAIT_OBJECT_0;
                if (!stopping) {
                    bool devices = sig->rebind.exchange(false),
                         sessions = sig->session_rebind.exchange(false);
                    if (devices || sessions)
                        bind(sessions);
                    if (recover_until && GetTickCount64() >= recover_until) {
                        recover_until = 0;
                        if (manager) {
                            prune_sessions();
                            enumerate_sessions();
                        } else
                            bind();
                    }
                }
                std::vector<Command> commands;
                std::vector<ComPtr<IAudioSessionControl>> incoming;
                {
                    std::lock_guard<std::mutex> lock(sig->mutex);
                    commands.swap(sig->commands);
                    incoming.swap(sig->incoming);
                }
                if (!stopping)
                    for (auto &c : incoming)
                        add(c.Get());
                for (auto &c : commands)
                    apply(c);
                if (stopping)
                    break;
                publish();
            }
        }
    };

    static void run(std::shared_ptr<Signal> s) noexcept {
        auto hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(hr)) {
            try {
                s->publish({{}, -1, true});
            } catch (...) {
                SetEvent(s->ready);
            }
            return;
        }
        try {
            Context c(s);
            c.run();
        } catch (...) {
            try {
                s->publish({{}, -1, true});
            } catch (...) {
                SetEvent(s->ready);
            }
        }
        CoUninitialize();
    }

public:
    Worker() : sig_(std::make_shared<Signal>()) {
        if (!sig_->valid())
            throw std::runtime_error("Audio event");
        thread_ = std::thread(run, sig_);
    }

    ~Worker() {
        sig_->receiver = nullptr;
        SetEvent(sig_->stop);
        if (thread_.joinable())
            thread_.join();
    }

    Worker(const Worker &) = delete;
    Worker &operator=(const Worker &) = delete;

    void attach(HWND h) {
        sig_->receiver = h;
        sig_->posted = false;
    }

    void detach() {
        sig_->receiver = nullptr;
    }

    Snapshot snapshot() {
        return sig_->snapshot();
    }

    void command(Command c) {
        sig_->command(std::move(c));
    }

    // A bounded initial wait solely to size the popup; all further updates use events.
    void initial() {
        WaitForSingleObject(sig_->ready, 250);
    }
};

struct Popup {
    Worker worker;
    HFONT font{};
    HWND window{}, mic{}, spatial{};
    RECT bounds{};
    unsigned dpi = 96;
    Snapshot data;
    int slots = 0, first = 0;
    gdi_engine::ScrollBar scroll;
    bool refreshing = false;
    unsigned spatial_request = 0, pending = 0;
    std::vector<std::wstring> spatial_labels;

    struct Row {
        HWND slider{}, mute{};
        std::wstring id, path, name;
        gdi_engine::IconOwner icon;
        int shown_mute = -1, shown_volume = -2;
        bool visible = false;
    };

    std::array<Row, 6> rows{};

    explicit Popup(HFONT f) : font(f) {
        worker.initial();
        data = worker.snapshot();
    }

    int px(int v) const {
        return gdi_engine::scale(v, dpi);
    }

    void set_position(HWND c, int value, bool writable = true) {
        gdi_engine::sync_native_slider(c, value, value >= 0, writable);
    }

    gdi_engine::SliderRowLayout row_layout(int i) const noexcept {
        return gdi_engine::slider_row_layout({static_cast<int>(bounds.left),
                                              static_cast<int>(bounds.top) + px(130 + i * 56),
                                              static_cast<int>(bounds.right - bounds.left), px(56)},
                                             dpi);
    }

    void invalidate_row(int i) {
        RECT r{bounds.left, bounds.top + px(130 + i * 56), bounds.right, bounds.top + px(130 + (i + 1) * 56)};
        InvalidateRect(window, &r, FALSE);
    }

    void invalidate_mic() {
        RECT r{bounds.right - px(53), bounds.top + px(44), bounds.right, bounds.top + px(70)};
        InvalidateRect(window, &r, FALSE);
    }

    void refresh_spatial() {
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

    void refresh() {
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

    void show_rows() {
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

    static bool init(HWND h, RECT r, unsigned dpi, void *p) noexcept {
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

    static void destroy(HWND, void *p) noexcept {
        auto &s = *static_cast<Popup *>(p);
        s.worker.detach();
        s.scroll.destroy();
        s.window = nullptr;
    }

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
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

    static bool message(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT &result, void *p) noexcept {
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
};

inline void show(HWND anchor, HFONT font) {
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

#endif
