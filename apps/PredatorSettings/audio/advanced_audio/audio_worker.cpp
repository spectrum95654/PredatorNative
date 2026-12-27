#include "audio/advanced_audio.hpp"

namespace advanced_audio {

std::wstring string_take(LPWSTR p) {
    struct Guard {
        LPWSTR p;

        ~Guard() {
            CoTaskMemFree(p);
        }
    } guard{p};

    return p ? p : L"";
}

std::wstring process_path(DWORD pid) {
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

void Worker::Context::clear_endpoints() {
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

Worker::Context::~Context() {
    clear_endpoints();
    if (enumerator && device_notify)
        enumerator->UnregisterEndpointNotificationCallback(cb.Get());
    std::lock_guard<std::mutex> lock(sig->mutex);
    sig->incoming.clear();
}

void Worker::Context::add(IAudioSessionControl *control) {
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

void Worker::Context::bind(bool recover) {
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

void Worker::Context::prune_sessions() {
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

void Worker::Context::enumerate_sessions() {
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

void Worker::Context::apply(const Command &c) {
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

void Worker::Context::publish() {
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

void Worker::Context::run() {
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

void Worker::run(std::shared_ptr<Signal> s) noexcept {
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

Worker::Worker() : sig_(std::make_shared<Signal>()) {
    if (!sig_->valid())
        throw std::runtime_error("Audio event");
    thread_ = std::thread(run, sig_);
}

Worker::~Worker() {
    sig_->receiver = nullptr;
    SetEvent(sig_->stop);
    if (thread_.joinable())
        thread_.join();
}
}
