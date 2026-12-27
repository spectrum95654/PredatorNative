#include "audio/advanced_audio.hpp"

namespace advanced_audio {

Signal::~Signal() {
    if (stop)
        CloseHandle(stop);
    if (wake)
        CloseHandle(wake);
    if (ready)
        CloseHandle(ready);
}

void Signal::publish(Snapshot s) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        current = std::move(s);
    }
    SetEvent(ready);
    auto h = receiver.load();
    if (h && !posted.exchange(true) && !PostMessageW(h, update_message, 0, 0))
        posted = false;
}

Snapshot Signal::snapshot() {
    posted = false;
    std::lock_guard<std::mutex> lock(mutex);
    return current;
}

void Signal::command(Command c) {
    std::lock_guard<std::mutex> lock(
        mutex); // coalesce adjacent writes to the same field without delaying drag
    if (!c.spatial_request && !commands.empty() && !commands.back().spatial_request &&
        commands.back().id == c.id && commands.back().mute == c.mute)
        commands.back() = std::move(c);
    else
        commands.push_back(std::move(c));
    notify();
}

HRESULT Callback::changed() noexcept {
    if (current())
        sig->notify();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Callback::QueryInterface(REFIID iid, void **p) {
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

ULONG STDMETHODCALLTYPE Callback::Release() {
    auto n = --refs;
    if (!n)
        delete this;
    return n;
}

HRESULT STDMETHODCALLTYPE Callback::OnSessionCreated(IAudioSessionControl *s) {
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

HRESULT STDMETHODCALLTYPE Callback::OnSessionDisconnected(AudioSessionDisconnectReason reason) {
    if (current() &&
        (reason == DisconnectReasonFormatChanged || reason == DisconnectReasonDeviceRemoval ||
         reason == DisconnectReasonServerShutdown))
        sig->session_rebind = true;
    return changed();
}
}
